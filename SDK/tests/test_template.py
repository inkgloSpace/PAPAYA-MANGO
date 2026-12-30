"""Generate and build independent projects; check identity metadata."""
import argparse
import pathlib
import json
import shutil
import subprocess
import sys
import tempfile

ROOT=pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"tools"))
import pack

p=argparse.ArgumentParser(description=__doc__)
p.add_argument("--cmake",default="cmake")
p.add_argument("--generator",default="Unix Makefiles")
args=p.parse_args()
def run(*cmd,cwd=None):
    subprocess.run([str(x) for x in cmd],cwd=cwd,check=True)
with tempfile.TemporaryDirectory(prefix="Papaya Developer ") as base:
    for language,index,clock in (("c",1,"hsi"),("cpp",2,"crystal")):
        dest=pathlib.Path(base)/f"App {language}"
        app_id=0x80001000+index
        cmd=[sys.executable,ROOT/"tools/new_app.py",dest,"--name","MyApp","--app-id",hex(app_id),
             "--version","1.2.3","--language",language,"--clock",clock,"--generator",args.generator]
        run(*cmd)
        run(args.cmake,"--preset","papaya",cwd=dest)
        run(args.cmake,"--build","--preset","papaya",cwd=dest)
        image=dest/"build/MyApp.bin";elf=dest/"build/MyApp.elf";package=dest/"build/MyApp.papaya"
        pack.validate_elf_vector(elf.read_bytes(),image.read_bytes())
        identity=pack.read_identity(package.read_bytes()[-480:-224])
        assert identity["name"]=="MyApp" and identity["version"]=="1.2.3" and identity["app_id"]==app_id
        assert not list((dest/"build").rglob("SDKSmoke.papaya"))
        main=dest/("main.cpp" if language=="cpp" else "main.c")
        before=main.read_bytes()
        assert subprocess.run([str(x) for x in cmd],capture_output=True).returncode!=0
        assert main.read_bytes()==before
    # UUID is minted once, stored in the project, and works in release mode
    # without any owner registry or application-ID request.
    generated=[]
    for language in ("c","cpp"):
        dest=pathlib.Path(base)/f"UUID {language}"
        run(sys.executable,ROOT/"tools/new_app.py",dest,"--name","UUIDApp",
            "--language",language,"--generator",args.generator)
        run(args.cmake,"--preset","papaya",cwd=dest)
        run(args.cmake,"--build","--preset","papaya",cwd=dest)
        package=dest/"build/UUIDApp.papaya"
        before=pack.read_identity(package.read_bytes()[-480:-224])
        assert before["app_id"] is None and before["mode"]==0
        assert before["app_uuid"] in (dest/"CMakeLists.txt").read_text()
        generated.append(before["app_uuid"])
        run(args.cmake,"--preset","papaya","-DPAPAYA_BUILD_RELEASE=ON",cwd=dest)
        run(args.cmake,"--build","--preset","papaya",cwd=dest)
        after=pack.read_identity(package.read_bytes()[-480:-224])
        assert after["app_uuid"]==before["app_uuid"] and after["mode"]==1
    assert generated[0]!=generated[1]
    guard=pathlib.Path(base)/"Stack Guard"
    run(sys.executable,ROOT/"tools/new_app.py",guard,"--name","StackGuard","--app-id","0x80002000",
        "--language","c","--generator",args.generator)
    run(args.cmake,"--preset","papaya",cwd=guard)
    source=guard/"main.c"
    for section in (".noinit",".noinit.extra",".custom_ram"):
        # The linker catches named .noinit; the independent ELF guard catches
        # a RAM orphan placed beyond the stack reserve regardless of linker symbols.
        source.write_text('volatile unsigned char buf[126*1024] __attribute__((section("'+section+'")));\n'
            'int main(void){buf[0]=1;buf[sizeof(buf)-1]=2;for(;;){}}\n')
        rejected=subprocess.run([args.cmake,"--build","--preset","papaya"],cwd=guard,capture_output=True)
        assert rejected.returncode!=0,section
        assert not (guard/"build/StackGuard.papaya").exists()
    invalid=pathlib.Path(base)/"invalid"
    assert subprocess.run([sys.executable,str(ROOT/"tools/new_app.py"),str(invalid),
        "--name","Invalid","--app-id","0x80000001"],capture_output=True).returncode!=0
    assert not invalid.exists()
    for app_id,name in (("1","HotToGo"),("0x80001000","SDKSmoke")):
        assert subprocess.run([sys.executable,str(ROOT/"tools/new_app.py"),str(invalid),
            "--name",name,"--app-id",app_id],capture_output=True).returncode!=0
        assert not invalid.exists()
    # A manually invoked packager cannot accidentally assign an official ID
    # or assign an SDK example's ID to a different application.
    for app_id in ("1","0x80000001"):
        assert subprocess.run([sys.executable,str(ROOT/"tools/pack.py"),str(image),
            str(invalid),"--elf",str(elf),"--app-id",app_id,"--app-name","MyApp",
            "--app-version","1.2.3"],capture_output=True).returncode!=0
        assert not invalid.exists()
    # Exercise a synthetic registered ID in an isolated copy, never the real
    # owner registry. Ensure metadata-only changes rebuild the package.
    isolated=pathlib.Path(base)/"Registered SDK"
    shutil.copytree(ROOT,isolated,ignore=shutil.ignore_patterns("build","out","__pycache__"))
    reg=isolated/"tools/application_registry.json"
    reg.write_text(json.dumps({"schema":1,"applications":[
        {"id":"0x70000000","name":"RegisteredApp","publisher":"TestFixture","status":"active"}]}))
    registered=pathlib.Path(base)/"Registered App"
    run(sys.executable,isolated/"tools/new_app.py",registered,"--name","RegisteredApp",
        "--app-id","0x70000000","--language","c","--generator",args.generator)
    run(args.cmake,"--preset","papaya",cwd=registered)
    run(args.cmake,"--build","--preset","papaya",cwd=registered)
    package=registered/"build/RegisteredApp.papaya"
    assert pack.read_identity(package.read_bytes()[-480:-224])["mode"]==0
    run(args.cmake,"--preset","papaya","-DPAPAYA_BUILD_RELEASE=ON",cwd=registered)
    run(args.cmake,"--build","--preset","papaya",cwd=registered)
    identity=pack.read_identity(package.read_bytes()[-480:-224])
    assert identity["mode"]==1 and identity["app_id"]==0x70000000
    # Explicit release flag is rejected for experimental IDs.
    assert subprocess.run([sys.executable,str(ROOT/"tools/pack.py"),str(image),
        str(invalid),"--elf",str(elf),"--app-id","0x80001000","--app-name","MyApp",
        "--app-version","1.2.3","--release"],capture_output=True).returncode!=0
    assert not invalid.exists()
    # Registry change must force package validation again, even if ELF stays
    # unchanged. No new package is accepted for a retired application.
    reg.write_text(json.dumps({"schema":1,"applications":[
        {"id":"0x70000000","name":"RegisteredApp","publisher":"TestFixture","status":"retired"}]}))
    assert subprocess.run([args.cmake,"--build","--preset","papaya"],cwd=registered,capture_output=True).returncode!=0
    assert not package.exists()
print("PASS: separate C/C++ projects, CMake presets, package metadata and no overwrite")
