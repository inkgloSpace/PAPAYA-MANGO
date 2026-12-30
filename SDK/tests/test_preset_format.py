"""PMP2 round-trip, damaged/mixed files and C/Python wire agreement."""
import pathlib
import os
import random
import shlex
import struct
import subprocess
import sys
import tempfile
import unittest
import uuid

ROOT=pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"tools"))
import preset_format as p

U="22eaa9bf-5a97-4d1c-adc2-6a9bdc5ef0ec"
V="e4191e56-59db-4a0a-8d43-f563b3aeec99"

def repair(block):
    b=bytearray(block)
    struct.pack_into("<I",b,508,p.crc32(b[:508]))
    return bytes(b)

class TestPreset(unittest.TestCase):
    def test_roundtrip(self):
        for size in (1,423,424,425,848,1024,16383,16384):
            payload=random.Random(size).randbytes(size)
            data=p.encode(payload,app_uuid=U,slot=4,schema=2,label="My Preset")
            meta,decoded=p.decode(data,expected_uuid=U,expected_hardware=1)
            self.assertEqual((meta["slot"],meta["schema"],decoded),(4,2,payload))
            self.assertEqual(p.decode(b"".join(data[i:i+512] for i in range(len(data)-512,-1,-512)))[1],payload)
            with self.assertRaises(ValueError):p.decode(data,expected_uuid=V)
            with self.assertRaises(ValueError):p.decode(data,expected_hardware=2)
    def test_invalid(self):
        data=p.encode(bytes(1025),app_uuid=U,slot=0,schema=1)
        foreign=p.encode(bytes(1025),app_uuid=V,slot=0,schema=1)
        for bad in (b"",data[:-1],data[:-512],data[:512]*3,foreign[:512]+data[512:]):
            with self.assertRaises(ValueError):p.decode(bad)
        for offset in (0,5,6,14,16,24,28,32,36,40,44,46,48,52,56,79,80,504,508):
            b=bytearray(data);b[offset]^=0xff
            with self.assertRaises(ValueError):p.decode(b)
        for payload in (b"",bytes(p.MAX_PAYLOAD+1)):
            with self.assertRaises(ValueError):p.encode(payload,app_uuid=U,slot=0,schema=1)
        with self.assertRaises(ValueError):p.encode(b"X",app_uuid=str(uuid.uuid1()),slot=0,schema=1)
        for field in ("slot","schema","hardware"):
            values=dict(app_uuid=U,slot=0,schema=1,hardware=1)
            values[field]=0xffffffff
            with self.assertRaises(ValueError):p.encode(b"X",**values)
        with self.assertRaises(ValueError):p.encode(b"x",app_uuid=U,slot=0,schema=1,label="../ bad/path")
    def test_semantics_and_c(self):
        # Valid sector CRC with invalid identity/length/index/label/padding.
        data=p.encode(b"test",app_uuid=U,slot=0,schema=1)
        invalid=[]
        for offset,value in ((4,3),(14,0),(16,0),(24,0),(32,0),(36,0),(44,1),(46,2),(48,1),(52,1),(56,255),(84,1)):
            b=bytearray(data);b[offset]=value
            invalid.append(repair(b))
        for x in invalid:
            with self.assertRaises(ValueError):p.decode(x)
        b=bytearray(data);b[80]^=1
        bad_full_crc=repair(b)
        with self.assertRaises(ValueError):p.decode(bad_full_crc)
        with tempfile.TemporaryDirectory() as tmp:
            d=pathlib.Path(tmp)
            source=d/"probe.c"
            source.write_text("""
#include <stdio.h>
#include "papaya/preset_format.h"
int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;
 uint8_t block[512];size_t n=fread(block,1,512,f);fclose(f);
 return n==512&&papaya_pmp2_block_valid(block)?0:1;
}
""")
            exe=d/("probe.exe" if os.name=="nt" else "probe")
            subprocess.run([*shlex.split(os.environ.get("CC","cc")),"-std=c11","-Wall","-Wextra","-Werror","-I"+str(ROOT/"include"),str(source),"-o",str(exe)],check=True)
            file=d/"sector"
            for x in [data,bad_full_crc,*invalid]:
                file.write_bytes(x)
                result=subprocess.run([str(exe),str(file)]).returncode
                self.assertEqual(result,0 if x in (data,bad_full_crc) else 1)

if __name__=="__main__":unittest.main()
