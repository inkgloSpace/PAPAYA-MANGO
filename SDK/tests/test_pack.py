import pathlib
import struct
import sys
import unittest
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
import pack

class PackageTests(unittest.TestCase):
    def setUp(self):
        self.image = struct.pack("<II",0x20020000,pack.APP+9)+bytes(504)
        self.identity = dict(app_id=0x80000002, name="SDKControls", version="0.0.1", mode=0, hardware=1)
    def test_package(self):
        image=pack.encode_uf2(self.image,self.identity)
        self.assertEqual(len(image),3*512)
        meta=image[-512+32:-512+288]
        self.assertEqual(pack.read_identity(meta)["app_id"],self.identity["app_id"])
        self.assertEqual(struct.unpack_from("<I",image,len(image)-512+12)[0],pack.META)
    def test_invalid_vectors(self):
        for sp,reset in [(0x20020004,pack.APP+9),(0x1000,pack.APP+9),(0x20020000,pack.APP+8),(0x20020000,pack.META+1)]:
            with self.assertRaises(ValueError):
                pack.encode_uf2(struct.pack("<II",sp,reset)+bytes(504),self.identity)
    def test_size(self):
        with self.assertRaises(ValueError):
            pack.encode_uf2(self.image+bytes(pack.MAX_IMAGE),self.identity)
        maximum=self.image+bytes(pack.MAX_IMAGE-len(self.image))
        self.assertEqual(len(pack.encode_uf2(maximum,self.identity))//512,pack.MAX_IMAGE//256+1)
    def test_invalid_identity(self):
        for key,value in [("app_id",0),("app_id",0xffffffff),("name","bad/name"),("version","x"*24),("hardware",0)]:
            with self.assertRaises(ValueError):
                pack.encode_uf2(self.image,dict(self.identity,**{key:value}))
    def test_address_guard(self):
        for addr in [pack.APP-256,pack.APP+1,pack.END]:
            with self.assertRaises(ValueError):
                pack.uf2_block(addr,bytes(256),0,1)
    def executable(self):
        """Minimal ELF32 executable: one ROM segment and one RAM BSS segment."""
        phoff=52; shoff=116; data_off=256
        names=b"\0.isr_vector\0.shstrtab\0"
        elf=bytearray(data_off+len(self.image)+len(names))
        elf[:16]=b"\x7fELF\x01\x01\x01"+bytes(9)
        struct.pack_into("<HHIIIIIHHHHHH",elf,16,2,40,1,pack.APP+9,phoff,shoff,0,
                         52,32,2,40,3,2)
        struct.pack_into("<8I",elf,phoff,1,data_off,pack.APP,pack.APP,len(self.image),len(self.image),5,4)
        struct.pack_into("<8I",elf,phoff+32,1,0,pack.SRAM_START,pack.APP+len(self.image),0,16,6,4)
        struct.pack_into("<10I",elf,shoff+40,1,1,2,pack.APP,data_off,8,0,0,4,0)
        struct.pack_into("<10I",elf,shoff+80,13,3,0,0,data_off+len(self.image),len(names),0,0,1,0)
        elf[data_off:data_off+len(self.image)]=self.image
        elf[data_off+len(self.image):]=names
        return elf
    def test_stack_reserve(self):
        elf=self.executable()
        struct.pack_into("<I",elf,52+32+20,128*1024)
        with self.assertRaisesRegex(ValueError,"stack reserve"):
            pack.validate_elf_vector(elf,self.image)
        struct.pack_into("<I",elf,52+32+20,128*1024-pack.STACK_RESERVE)
        self.assertEqual(pack.validate_elf_vector(elf,self.image),128*1024-pack.STACK_RESERVE)
        # Orphan RAM section independently rejected even if program header is safe.
        elf=self.executable()
        struct.pack_into("<10I",elf,116,0,8,2,pack.SRAM_END-32,0,32,0,0,4,0)
        with self.assertRaisesRegex(ValueError,"stack reserve"):
            pack.validate_elf_vector(elf,self.image)
    def test_elf_boundaries(self):
        elf=self.executable()
        self.assertEqual(pack.validate_elf_vector(elf,self.image),16)
        # Corrupt load address, virtual address, lengths, entry and directory.
        for off,value in [
            (52+12,pack.APP-4),(52+12,pack.META),(52+12,pack.END),
            (52+8,0x08000000),(52+8,pack.END),(52+16,len(self.image)+4),
            (52+20,pack.MAX_IMAGE+1),(52+32+8,pack.SRAM_END-8),
            (52+32+8,pack.END),(24,pack.APP+11),(28,0xFFFFFFFF),
            (116+40+12,pack.END),
        ]:
            bad=bytearray(elf);struct.pack_into("<I",bad,off,value)
            with self.assertRaises(ValueError):pack.validate_elf_vector(bad,self.image)
        altered=bytearray(self.image);altered[40]=1
        with self.assertRaises(ValueError):pack.validate_elf_vector(elf,altered)
        with self.assertRaises(ValueError):pack.validate_elf_vector(elf,self.image+b"\0")
        with self.assertRaises(ValueError):pack.validate_elf_vector(elf[:100],self.image)
if __name__=="__main__": unittest.main()
