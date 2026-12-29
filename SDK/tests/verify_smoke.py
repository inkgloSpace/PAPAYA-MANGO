"""Verify an example application image and its independent manifest fields."""
import pathlib
import struct
import sys
import zlib

if len(sys.argv) not in (3, 4):
    raise SystemExit("usage: verify_smoke.py SDKSmoke.bin SDKSmoke.papaya [app-id]")
data, uf2 = (pathlib.Path(arg).read_bytes() for arg in sys.argv[1:3])
expected_id = int(sys.argv[3], 0) if len(sys.argv) == 4 else 0x80000001
app, meta, end = 0x08010000, 0x0805FF00, 0x08060000
assert 8 <= len(data) <= meta - app
sp, reset = struct.unpack_from("<II", data)
assert sp == 0x20020000 and reset & 1 and app <= (reset & ~1) < app + len(data)
assert len(uf2) % 512 == 0
blocks = {}
count = len(uf2) // 512
for i in range(count):
    chunk = uf2[i*512:(i+1)*512]
    a,b,flags,addr,n,index,total,family = struct.unpack_from("<8I", chunk)
    assert (a,b,flags,n,index,total,family) == (0x0A324655,0x9E5D5157,0x2000,256,i,count,0xD37B5A11)
    assert app <= addr <= end - 256 and addr % 256 == 0 and addr not in blocks
    assert struct.unpack_from("<I", chunk,508)[0] == 0x0AB16F30
    blocks[addr] = chunk[32:288]
manifest = blocks.pop(meta)
assert sorted(blocks) == list(range(app,app+((len(data)+255)//256)*256,256))
payload = b"".join(blocks[a] for a in sorted(blocks))
assert payload[:len(data)] == data and payload[len(data):] == b"\xff"*(len(payload)-len(data))
assert struct.unpack_from("<8I",manifest) == (0x41504150,0x31465532,1,app,len(data),zlib.crc32(data)&0xffffffff,0xD37B5A11,0x8C4A70E1)
assert manifest[32:36] == b"PAID"
assert struct.unpack_from("<I",manifest,40)[0] == expected_id
assert zlib.crc32(manifest[:156]) & 0xffffffff == struct.unpack_from("<I",manifest,156)[0]
print(f"PASS: {len(data)} payload bytes, {count} UF2 blocks, correct vectors/manifest/test identity; app sector only")
