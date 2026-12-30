#!/usr/bin/env python3
"""Papaya Mango application packager.

Only accepts a Papaya application already linked at 0x08010000.
Outputs Microsoft UF2 with a Papaya-specific family ID and a 256-byte
CRC32 manifest block at 0x0805FF00. Rejects images overlapping sector 7.
"""
from __future__ import annotations

import argparse
import pathlib
import struct
import zlib
import re
import datetime
from app_identity import validate_package_identity, validate_uuid_identity, parse_uuid

APP = 0x08010000
META = 0x0805FF00
END = 0x08060000
SRAM_START = 0x20000000
SRAM_END = 0x20020000
FAMILY = 0xD37B5A11
MAGIC0 = 0x41504150
MAGIC1 = 0x31465532
MAGIC_END = 0x8C4A70E1
UF2_START0 = 0x0A324655
UF2_START1 = 0x9E5D5157
UF2_END = 0x0AB16F30
UF2_FLAGS = 0x2000
BLOCK_DATA = 256
MAX_IMAGE = META - APP
STACK_RESERVE = 4096


def validate_binary(data: bytes) -> None:
    if len(data) < 8:
        raise ValueError("Firmware too short for Cortex-M vector table")
    if len(data) > MAX_IMAGE:
        raise ValueError(
            f"Firmware exceeds app limit: {len(data)} > {MAX_IMAGE} bytes; "
            f"sector 7 starts at 0x{END:08X}"
        )
    sp, reset = struct.unpack_from("<II", data)
    if not (SRAM_START <= sp <= SRAM_END and sp % 8 == 0):
        raise ValueError(f"Invalid STM32F411 initial stack pointer: 0x{sp:08X}")
    if (reset & 1) == 0:
        raise ValueError(f"Reset handler missing Thumb bit: 0x{reset:08X}")
    entry = reset & ~1
    if not (APP <= entry < APP + len(data)):
        raise ValueError(
            f"Reset handler 0x{reset:08X} is not linked inside "
            f"0x{APP:08X}..0x{APP + len(data) - 1:08X}"
        )


# PAID v1/v2 at manifest offset 32. The original 32 bytes remain unchanged.
# v2 repurposes the 16 reserved bytes for RFC UUIDv4 in network byte order.
# The 32-bit ID word is UNKNOWN_U32 in v2, never a truncated UUID.
# CRC covers those 32 bytes and extension bytes 0..123 (binds metadata to image).
IDENTITY_FORMAT = "<4sHHIIIII32s24s20sI16s"
IDENTITY_BYTES = 128
IDENTITY_OFFSET = 32
IDENTITY_MAGIC = b"PAID"
UNKNOWN_U32 = 0xFFFFFFFF

def _identity_text(value: str, limit: int) -> bytes:
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9 ._+\-]*", value):
        raise ValueError("Invalid application identity text")
    b = value.encode("ascii")
    if len(b) >= limit:
        raise ValueError("Application identity text too long")
    return b.ljust(limit, b"\0")

def identity_extension(base: bytes, identity: dict) -> bytes:
    app_uuid = identity.get("app_uuid")
    app_id = identity.get("app_id")
    if app_uuid is not None:
        if app_id is not None:
            raise ValueError("UUID and legacy ID must not both be present")
        version, identity_id, reserved = 2, UNKNOWN_U32, parse_uuid(app_uuid).bytes
    else:
        if type(app_id) is not int or not 0 < app_id < UNKNOWN_U32:
            raise ValueError("Invalid legacy application ID")
        version, identity_id, reserved = 1, app_id, bytes(16)
    mode = identity["mode"]
    hardware = identity["hardware"]
    sram = identity.get("static_sram", UNKNOWN_U32)
    date = identity.get("build_date", 0)
    commit = identity.get("commit", bytes(20))
    flags = identity.get("flags", 0)
    if mode not in ((0, 1) if version == 2 else (0, 1, 2)):
        raise ValueError("Invalid application ID or build mode")
    if not 0 < hardware < UNKNOWN_U32 or not (0 <= sram <= 131072 or sram == UNKNOWN_U32):
        raise ValueError("Invalid hardware revision or static SRAM")
    if date:
        datetime.date(date//10000, (date//100)%100, date%100)
    if len(commit) != 20 or flags not in (0, 1, 2) or (not any(commit) and flags):
        raise ValueError("Invalid Git provenance")
    ext = struct.pack(IDENTITY_FORMAT, IDENTITY_MAGIC, version, IDENTITY_BYTES,
        identity_id, mode, hardware, sram, date,
        _identity_text(identity["name"], 32), _identity_text(identity["version"], 24),
        commit, flags, reserved)
    assert len(ext) == 124
    return ext + struct.pack("<I", zlib.crc32(base + ext) & 0xffffffff)

def read_identity(manifest: bytes):
    if len(manifest) != 256:
        raise ValueError("Invalid manifest size")
    ext = manifest[32:160]
    if manifest[32:] == bytes([255])*224:
        return None
    if manifest[160:] != bytes([255])*96:
        raise ValueError("Unexpected manifest tail")
    if zlib.crc32(manifest[:32]+ext[:124]) & 0xffffffff != struct.unpack_from("<I", ext,124)[0]:
        raise ValueError("Invalid identity CRC")
    magic,v,n,app_id,mode,hardware,sram,date,name,version,commit,flags,reserved = struct.unpack(IDENTITY_FORMAT,ext[:124])
    if (magic,n)!=(IDENTITY_MAGIC,128) or v not in (1,2):
        raise ValueError("Unsupported identity extension")
    identity=dict(app_id=app_id,mode=mode,hardware=hardware,static_sram=sram,build_date=date,
        name=name.split(b"\0",1)[0].decode("ascii"),version=version.split(b"\0",1)[0].decode("ascii"),commit=commit,flags=flags)
    if v == 1:
        if any(reserved):
            raise ValueError("Unexpected legacy reserved bytes")
    else:
        if app_id != UNKNOWN_U32:
            raise ValueError("UUID metadata cannot carry a numeric App ID")
        import uuid
        identity["app_id"] = None
        identity["app_uuid"] = str(parse_uuid(uuid.UUID(bytes=reserved)))
    if identity_extension(manifest[:32],identity)!=ext:
        raise ValueError("Noncanonical identity extension")
    return identity

def make_manifest(data: bytes, identity: dict | None = None) -> bytes:
    validate_binary(data)
    crc = zlib.crc32(data) & 0xFFFFFFFF
    fields = struct.pack(
        "<8I", MAGIC0, MAGIC1, 1, APP, len(data), crc, FAMILY, MAGIC_END
    )
    return (fields + (identity_extension(fields, identity) if identity is not None else b"")).ljust(BLOCK_DATA, b"\xff")


def uf2_block(address: int, payload: bytes, index: int, count: int) -> bytes:
    if len(payload) != BLOCK_DATA:
        raise ValueError("UF2 payload must be exactly 256 bytes")
    if address & (BLOCK_DATA - 1):
        raise ValueError("UF2 target not 256-byte aligned")
    if not (APP <= address and address + BLOCK_DATA <= END):
        raise ValueError(f"UF2 block 0x{address:08X} outside application region")
    header = struct.pack(
        "<8I", UF2_START0, UF2_START1, UF2_FLAGS,
        address, BLOCK_DATA, index, count, FAMILY
    )
    block = header + payload
    return block.ljust(508, b"\0") + struct.pack("<I", UF2_END)


def encode_uf2(data: bytes, identity: dict | None = None) -> bytes:
    validate_binary(data)
    pieces = [
        data[i : i + BLOCK_DATA].ljust(BLOCK_DATA, b"\xff")
        for i in range(0, len(data), BLOCK_DATA)
    ]
    count = len(pieces) + 1
    blocks = [
        uf2_block(APP + i * BLOCK_DATA, payload, i, count)
        for i, payload in enumerate(pieces)
    ]
    blocks.append(uf2_block(META, make_manifest(data, identity), count - 1, count))
    return b"".join(blocks)


def validate_elf_vector(elf: bytes, app: bytes) -> int:
    """Check ELF bounds and binary correspondence; return static RAM high-water bytes."""
    validate_binary(app)
    sp = struct.unpack_from("<I", app)[0]
    if sp < SRAM_START + STACK_RESERVE:
        raise ValueError("Initial stack pointer leaves less than 4 KiB stack reserve")
    ram_limit = sp - STACK_RESERVE
    ram_high = SRAM_START
    runtime_ranges = []
    if len(elf) < 52 or elf[:4] != b"\x7fELF" or elf[4] != 1 or elf[5] != 1:
        raise ValueError("Not a 32-bit little-endian ELF")
    if struct.unpack_from("<H", elf, 18)[0] != 40:
        raise ValueError("ELF is not ARM architecture")
    if struct.unpack_from("<H", elf, 16)[0] != 2:
        raise ValueError("ELF must be an executable image")
    if struct.unpack_from("<I", elf, 24)[0] != struct.unpack_from("<I", app, 4)[0]:
        raise ValueError("ELF entry differs from reset vector")
    phoff = struct.unpack_from("<I", elf, 28)[0]
    phentsize, phnum = struct.unpack_from("<HH", elf, 42)
    if phentsize != 32 or not phnum or phoff < 52 or phoff + phnum * phentsize > len(elf):
        raise ValueError("Invalid ELF program header directory")
    loads = []
    for i in range(phnum):
        kind, off, vma, lma, filesz, memsz, flags, align = struct.unpack_from("<8I", elf, phoff + 32*i)
        if kind != 1:  # PT_LOAD
            continue
        if filesz > memsz or off > len(elf) or filesz > len(elf) - off:
            raise ValueError("Invalid ELF load segment")
        in_app = APP <= vma < META and memsz <= META - vma
        in_ram = SRAM_START <= vma < SRAM_END and memsz <= SRAM_END - vma
        if memsz and not (in_app or in_ram):
            raise ValueError("ELF runtime segment overlaps a protected or unsupported memory region")
        if memsz:
            runtime_ranges.append((vma, vma + memsz))
            if in_ram:
                if vma + memsz > ram_limit:
                    raise ValueError("ELF RAM segment overlaps minimum stack reserve")
                ram_high = max(ram_high, vma + memsz)
        if filesz:
            if not (APP <= lma < META and filesz <= META - lma):
                raise ValueError("ELF load segment overlaps bootloader, manifest or protected storage")
            if in_app and lma != vma:
                raise ValueError("ELF flash segment VMA/LMA mismatch")
            start = lma - APP
            if start + filesz > len(app) or app[start:start+filesz] != elf[off:off+filesz]:
                raise ValueError("ELF load segment differs from application binary")
            loads.append((start, start + filesz))
    runtime_ranges.sort()
    if any(a[1] > b[0] for a,b in zip(runtime_ranges,runtime_ranges[1:])):
        raise ValueError("ELF runtime segments overlap")
    if not loads:
        raise ValueError("ELF has no file-backed application segment")
    loads.sort()
    if loads[0][0] != 0 or loads[0][1] < 8 or loads[-1][1] != len(app):
        raise ValueError("ELF load range does not match application binary")
    previous = 0
    for start, end in loads:
        if start < previous:
            raise ValueError("ELF load segments overlap")
        # objcopy fills gaps between loadable sections with zero by default.
        if any(app[previous:start]):
            raise ValueError("Unexpected binary content outside ELF load segments")
        previous = end
    section_offset = struct.unpack_from("<I", elf, 32)[0]
    entry_bytes = struct.unpack_from("<H", elf, 46)[0]
    section_count = struct.unpack_from("<H", elf, 48)[0]
    names_index = struct.unpack_from("<H", elf, 50)[0]
    if entry_bytes != 40 or section_count == 0 or names_index >= section_count:
        raise ValueError("Invalid ELF section directory")
    if section_offset + entry_bytes * section_count > len(elf):
        raise ValueError("Truncated ELF section directory")
    def section(index: int) -> tuple[int, ...]:
        return struct.unpack_from("<10I", elf, section_offset + index * entry_bytes)
    names = section(names_index)
    if names[4] + names[5] > len(elf):
        raise ValueError("Invalid ELF section string table")
    table = elf[names[4]:names[4] + names[5]]
    found_vector = False
    for i in range(section_count):
        sh = section(i)
        if sh[2] & 2 and sh[5]:  # SHF_ALLOC
            vma, size = sh[3], sh[5]
            if not (APP <= vma < META and size <= META-vma or
                    SRAM_START <= vma < SRAM_END and size <= SRAM_END-vma):
                raise ValueError("ELF allocated section outside application and SRAM")
            if SRAM_START <= vma < SRAM_END:
                if vma + size > ram_limit:
                    raise ValueError("ELF RAM section overlaps minimum stack reserve")
                ram_high = max(ram_high, vma + size)
        off = sh[0]
        if off >= len(table):
            continue
        end = table.find(b"\0", off)
        if end < 0:
            continue
        if table[off:end] == b".isr_vector":
            if sh[3] != APP:
                raise ValueError(f"ELF vector address 0x{sh[3]:08X} != 0x{APP:08X}")
            if sh[5] < 8 or sh[4] + 8 > len(elf):
                raise ValueError("ELF .isr_vector truncated")
            if elf[sh[4]:sh[4] + 8] != app[:8]:
                raise ValueError("ELF and BIN vector entries mismatch")
            found_vector = True
    if not found_vector:
        raise ValueError("ELF has no .isr_vector section")
    return ram_high - SRAM_START


def main() -> None:
    p = argparse.ArgumentParser(description="Package a Papaya Mango application")
    p.add_argument("binary", type=pathlib.Path)
    p.add_argument("output", type=pathlib.Path)
    p.add_argument("--elf", type=pathlib.Path, required=True)
    ids = p.add_mutually_exclusive_group(required=True)
    ids.add_argument("--app-id", type=lambda x: int(x, 0), help="Legacy numeric ID")
    ids.add_argument("--app-uuid", help="Application UUIDv4")
    p.add_argument("--app-name", required=True)
    p.add_argument("--app-version", required=True)
    p.add_argument("--hardware-revision", type=int, default=1)
    p.add_argument("--release", action="store_true", help="Mark a distribution build (legacy IDs retain registry rules)")
    args = p.parse_args()
    try:
        if args.app_uuid is not None:
            args.app_uuid = validate_uuid_identity(args.app_uuid, args.app_name)
        else:
            validate_package_identity(args.app_id, args.app_name, release=args.release)
        data = args.binary.read_bytes()
        validate_binary(data)
        static_sram = validate_elf_vector(args.elf.read_bytes(), data)
        identity = dict(app_id=args.app_id, name=args.app_name, version=args.app_version,
                        mode=1 if args.release else 0, hardware=args.hardware_revision,
                        static_sram=static_sram)
        if args.app_uuid is not None:
            identity["app_uuid"] = args.app_uuid
        payload = encode_uf2(data, identity)
        args.output.write_bytes(payload)
    except (ValueError, OSError) as exc:
        p.error(str(exc))
    print(f"{args.output}: {len(data)} payload bytes, {len(payload)//512} blocks")


if __name__ == "__main__":
    main()
