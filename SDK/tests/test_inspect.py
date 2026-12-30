import pathlib
import struct
import sys
import unittest
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
import app_identity
import inspect_package
import pack

class InspectorTests(unittest.TestCase):
    def setUp(self):
        self.payload=struct.pack("<II",0x20020000,pack.APP+9)+bytes(507)
        self.identity=dict(app_id=0x80001000,name="ExampleApp",version="1.0.0",mode=0,hardware=1)
        self.package=pack.encode_uf2(self.payload,self.identity)
    def test_report(self):
        report=inspect_package.inspect(self.package)
        self.assertEqual(report["identity"]["app_id"],"0x80001000")
        self.assertEqual(report["payload_bytes"],len(self.payload))
        self.assertEqual(report["identity"]["hardware"],1)
        self.assertIsNone(inspect_package.inspect(pack.encode_uf2(self.payload))["identity"])
        # Inspection is not restricted to SDK development IDs.
        official=pack.encode_uf2(self.payload,dict(self.identity,app_id=1,mode=1))
        self.assertEqual(inspect_package.inspect(official)["identity"]["app_id"],"0x00000001")
        self.assertEqual(inspect_package.inspect(b"".join(
            self.package[i:i+512] for i in range(len(self.package)-512,-1,-512)))["payload_bytes"],
            len(self.payload))
    def test_corruption(self):
        cases=[(0,0),(8,0),(12,pack.APP-256),(12,pack.END),(12,pack.APP+1),
               (16,128),(20,99),(24,99),(28,0),(508,0),
               (512+12,pack.APP),(512+20,0),
               (512+32,1),(288,1),(len(self.package)-512+32+16,0),
               (len(self.package)-512+32+24,0),(len(self.package)-512+32+42,1),
               (len(self.package)-512+32+160,0)]
        for offset,value in cases:
            bad=bytearray(self.package);struct.pack_into("<I",bad,offset,value)
            with self.subTest(offset=offset,value=value), self.assertRaises(ValueError):
                inspect_package.inspect(bad)
        for bad in [b"",self.package[:-1],self.package[:-512],self.package[:512]*4]:
            with self.assertRaises(ValueError):inspect_package.inspect(bad)
    def test_uuid_identity(self):
        import uuid
        u=str(uuid.uuid4())
        identity=dict(self.identity,app_id=None,app_uuid=u,mode=1)
        package=pack.encode_uf2(self.payload,identity)
        report=inspect_package.inspect(package)["identity"]
        self.assertIsNone(report["app_id"])
        self.assertEqual(report["app_uuid"],u)
        self.assertEqual(report["mode"],1)
        for bad in (dict(identity,app_id=1),dict(identity,app_uuid="invalid"),
                    dict(identity,app_uuid=str(uuid.uuid1())),dict(identity,mode=2)):
            with self.assertRaises(ValueError):pack.encode_uf2(self.payload,bad)
        manifest=bytearray(pack.make_manifest(self.payload,identity))
        for offset,value in ((36,3),(40,1),(146,0),(148,0),(160,0)):
            corrupted=bytearray(manifest);corrupted[offset]=value
            # Recompute CRC so semantic, not just integrity, checks are tested.
            import zlib
            struct.pack_into("<I",corrupted,156,zlib.crc32(corrupted[:156])&0xffffffff)
            with self.assertRaises(ValueError):pack.read_identity(corrupted)
        self.assertEqual(app_identity.validate_uuid_identity(u,"IndependentApp"),u)
        with self.assertRaises(ValueError):app_identity.validate_uuid_identity(u,"HotToGo")
    def test_identity_policy(self):
        for i in (0,1,0x7fffffff,0x80000000,0x80000001,0xffffffff,0x100000000):
            with self.assertRaises(ValueError):app_identity.validate_development_id(i)
        for i in (0x8000000a,0xfffffffe):
            app_identity.validate_development_id(i)
        for i,name in enumerate(app_identity.EXAMPLE_NAMES,1):
            app_identity.validate_package_identity(0x80000000+i,name)
            with self.assertRaises(ValueError):
                app_identity.validate_package_identity(0x80000000+i,"OtherApp")
        with self.assertRaises(ValueError):
            app_identity.validate_package_identity(0x80001000,"SDKSmoke")
        with self.assertRaises(ValueError):
            app_identity.validate_package_identity(1,"HotToGo")
if __name__=="__main__":unittest.main()
