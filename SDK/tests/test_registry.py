import copy
import json
from pathlib import Path
import sys
import tempfile
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import app_identity as ids

def document(*entries):
    return {"schema":1,"applications":list(entries)}

def entry(app_id=ids.REGISTERED_FIRST,name="DemoApp",publisher="Developer",status="active"):
    return dict(id=f"0x{app_id:08X}",name=name,publisher=publisher,status=status)

class RegistryTests(unittest.TestCase):
    def test_release_mode(self):
        a=entry();data=document(a)
        ids.validate_package_identity(ids.REGISTERED_FIRST,"DemoApp",registry=data)
        ids.validate_package_identity(ids.REGISTERED_FIRST,"DemoApp",registry=data,release=True)
        for app_id,name,registry in [
            (ids.REGISTERED_FIRST,"DemoApp",document()),
            (ids.REGISTERED_FIRST,"Wrong",data),
            (ids.REGISTERED_FIRST,"DemoApp",document(entry(status="retired"))),
            (0x80001000,"DemoApp",data),(1,"HotToGo",data),(0x43485254,"CandyHearts",data),
            (0x80000001,"SDKSmoke",data)]:
            with self.assertRaises(ValueError):
                ids.validate_package_identity(app_id,name,registry=registry,release=True)
        for name in ("Hot To Go","Candy_Hearts","demo-app","sdk smoke"):
            with self.assertRaises(ValueError):
                ids.validate_package_identity(0x80001000,name,registry=data)
    def test_duplicate_and_invalid(self):
        for data in (document(entry(),entry(name="Other")),document(entry(),entry(ids.REGISTERED_FIRST+1,"demo-app")),
                     document(entry(0x43485254)),document(entry(name="Candy Hearts")),document(entry(status="unknown")),
                     document(entry(publisher="")),document(entry(name="bad/name")),{"schema":True,"applications":[]}):
            with self.assertRaises(ValueError):ids.validate_registry(data)
    def test_transition(self):
        old=document(entry());new=document(entry(),entry(ids.REGISTERED_FIRST+1,"Other"))
        ids.validate_registry_transition(old,new)
        retired=document(entry(status="retired"))
        ids.validate_registry_transition(old,retired)
        for a,b in ((old,document()),(old,document(entry(name="Other"))),
                    (old,document(entry(publisher="Another"))),(retired,old)):
            with self.assertRaises(ValueError):ids.validate_registry_transition(a,b)
    def test_json(self):
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)/"registry.json"
            path.write_text(json.dumps(document(entry())))
            self.assertEqual(ids.read_registry(path),document(entry()))
            path.write_text('{"schema":1,"schema":2,"applications":[]}')
            with self.assertRaises(ValueError):ids.read_registry(path)
            with self.assertRaises(ValueError):ids.read_registry(path.with_suffix(".missing"))
if __name__=="__main__":unittest.main()
