#!/usr/bin/env python3
"""Read-only validation and identity report for Papaya application packages."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import zlib

from pack import (APP, META, END, MAX_IMAGE, BLOCK_DATA, FAMILY, MAGIC0, MAGIC1,
                  MAGIC_END, UF2_START0, UF2_START1, UF2_END, UF2_FLAGS,
                  read_identity, validate_binary)
MAX_BLOCKS = MAX_IMAGE // BLOCK_DATA + 1

def inspect(data: bytes) -> dict:
    if len(data) % 512 or not 2 <= len(data)//512 <= MAX_BLOCKS:
        raise ValueError("Invalid package length")
    total = len(data)//512
    blocks, indexes = {}, set()
    for offset in range(0, len(data), 512):
        block = data[offset:offset+512]
        a,b,flags,address,size,index,count,family = struct.unpack_from("<8I",block)
        if (a,b,flags,size,count,family) != (UF2_START0,UF2_START1,UF2_FLAGS,BLOCK_DATA,total,FAMILY):
            raise ValueError("Invalid block header")
        if struct.unpack_from("<I",block,508)[0] != UF2_END:
            raise ValueError("Invalid block footer")
        if address % BLOCK_DATA or not APP <= address < END:
            raise ValueError("Block targets protected or unaligned address")
        if index >= total or index in indexes or address in blocks:
            raise ValueError("Duplicate or invalid block index/address")
        if (index==total-1 and address!=META) or (index!=total-1 and address!=APP+index*BLOCK_DATA):
            raise ValueError("Unexpected target/index mapping")
        if any(block[32+BLOCK_DATA:508]):
            raise ValueError("Unexpected UF2 padding")
        indexes.add(index)
        blocks[address] = block[32:32+BLOCK_DATA]
    manifest=blocks.pop(META,None)
    if manifest is None:
        raise ValueError("Missing application manifest")
    a,b,version,start,size,crc,family,end=struct.unpack_from("<8I",manifest)
    if (a,b,version,start,family,end)!=(MAGIC0,MAGIC1,1,APP,FAMILY,MAGIC_END) or not 8<=size<=MAX_IMAGE:
        raise ValueError("Invalid application manifest")
    expected_count=(size+BLOCK_DATA-1)//BLOCK_DATA
    if len(blocks)!=expected_count or set(blocks)!=set(range(APP,APP+expected_count*BLOCK_DATA,BLOCK_DATA)):
        raise ValueError("Missing or unexpected payload blocks")
    padded=b"".join(blocks[a] for a in sorted(blocks))
    payload=padded[:size]
    if padded[size:]!=b"\xff"*(len(padded)-size) or zlib.crc32(payload)&0xffffffff!=crc:
        raise ValueError("Payload CRC or padding mismatch")
    validate_binary(payload)
    identity=read_identity(manifest)
    if identity:
        if identity["app_id"] is not None:
            identity["app_id"]=f"0x{identity['app_id']:08X}"
        identity["commit"]=identity["commit"].hex() if any(identity["commit"]) else None
        if identity["static_sram"]==0xffffffff:identity["static_sram"]=None
        if identity["build_date"]==0:identity["build_date"]=None
    return dict(format="papaya",blocks=total,payload_bytes=size,
                payload_crc32=f"{crc:08X}",sha256=hashlib.sha256(data).hexdigest(),
                identity=identity)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package",type=Path)
    parser.add_argument("--hardware-revision",type=int,help="Require a matching identity hardware revision")
    args=parser.parse_args()
    try:
        with args.package.open("rb") as stream:
            data=stream.read(MAX_BLOCKS*512+1)
        report=inspect(data)
        if args.hardware_revision is not None:
            if not 0<args.hardware_revision<0xffffffff:
                raise ValueError("Invalid expected hardware revision")
            if report["identity"] is None or report["identity"]["hardware"]!=args.hardware_revision:
                raise ValueError("Hardware identity does not match requested revision")
    except (OSError,ValueError) as exc:
        parser.error(str(exc))
    print(json.dumps(report,indent=2))

if __name__=="__main__":
    main()
