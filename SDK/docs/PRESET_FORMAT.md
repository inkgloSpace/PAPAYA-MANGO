# Portable presets (PMP2)

PMP2 is a binary interchange container for UUID-based applications. The extension is `.pmp`; the bytes identify the format. Each application owns its own serialization, schema version, logical preset keys and labels. The format is independent of musical processing and internal flash addresses.

PMP2 transfer requires a compatible Papaya bootloader. The original Hot to Go preset format remains supported independently. See [Storage](STORAGE.md) for on-device usage and transfer.

## Identity and data

A preset belongs to the UUID declared in its application's PAID v2 metadata. UUID bytes use canonical RFC 9562 network byte order. Use the same UUID across app versions. A numeric legacy identity is never converted to a UUID by truncation or guessing. The original Hot to Go PMP1 format remains separate.

An application chooses a nonnegative logical key (0–0xFFFFFFFE) and a nonzero schema version (1–0xFFFFFFFE). Keys are not physical addresses. A file carries one opaque preset payload of 1–16,384 bytes; the limit fits a 20 KiB transfer staging slot including framing. The optional display label is 0–23 ASCII characters (letters, digits, space, dot, underscore, hyphen); the filename is not part of the identity. The recipient application must understand the schema before interpreting the stored bytes.

## Wire layout

A file consists of 512-byte sectors. Numeric fields are unsigned little-endian. Every sector repeats the record descriptor so USB writes can be assembled out of order. All fields except block index must agree across the file; trailing data and label bytes are zero-filled.

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 4 | ASCII PMP2 |
| 4 | 2 | Container version 2 |
| 6 | 2 | Header size 80 |
| 8 | 16 | Application UUIDv4 |
| 24 | 4 | Hardware revision (nonzero, not all ones) |
| 28 | 4 | Logical preset key |
| 32 | 4 | Application schema version |
| 36 | 4 | Total opaque payload bytes |
| 40 | 4 | IEEE CRC32 of complete unpadded payload in index order |
| 44 | 2 | Zero-based block index |
| 46 | 2 | Total blocks = ceil(payload bytes / 424), maximum 39 |
| 48 | 8 | Reserved, all zero |
| 56 | 24 | Optional label, NUL terminated and zero padded |
| 80 | 424 | Payload segment; unused final bytes zero |
| 504 | 4 | ASCII END2 |
| 508 | 4 | IEEE CRC32 of bytes 0–507 |

A complete file must contain every block index exactly once, with matching descriptor, valid block CRCs and valid whole-payload CRC. A USB receiver may accept an exact duplicate retransmission without counting it twice; a conflicting duplicate invalidates the staged file. Always verify the target UUID and hardware revision before committing. CRCs detect corruption, not authenticity. This format is not a storage allocation grant or code signature.

## Host tooling

From the SDK directory:

```sh
python3 tools/preset_format.py pack payload.bin MyPreset.pmp --app-uuid YOUR-APP-UUID --slot 0 --schema 1 --label "My Preset"
python3 tools/preset_format.py inspect MyPreset.pmp
```

Replace YOUR-APP-UUID with the identity from your application project. For embedded validation, include `papaya/preset_format.h`. The header checks one sector at a time; it does not receive a USB file or write to storage.
