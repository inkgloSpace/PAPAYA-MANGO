"""Validate freestanding C++ startup and teardown on an instruction model."""
import pathlib
import struct
import subprocess
import sys
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_THUMB,UC_MODE_MCLASS,UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_SP,UC_ARM_REG_PC

elf=pathlib.Path(sys.argv[1]); image=pathlib.Path(sys.argv[2]).read_bytes()
symbols={x[2]:int(x[0],16) for line in subprocess.check_output(
    ["arm-none-eabi-nm","-n",str(elf)],text=True).splitlines() if len(x:=line.split())==3}
uc=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
uc.mem_map(0x08010000,0x50000);uc.mem_write(0x08010000,image)
uc.mem_map(0x20000000,0x20000);uc.mem_write(0x20000000,b"\xa5"*0x20000)
uc.mem_map(0xE0000000,0x100000)
sp,entry=struct.unpack_from("<II",image);uc.reg_write(UC_ARM_REG_SP,sp)
def write(uc,access,address,size,value,user):
    assert 0x20000000<=address<0x20020000 or address in (0xE000ED08,0xE000ED88,0xE000ED04),hex(address)
uc.hook_add(UC_HOOK_MEM_WRITE,write)
uc.emu_start(entry,symbols["Default_Handler"],count=1000000)
def read(name):return struct.unpack("<I",uc.mem_read(symbols[name],4))[0]
assert uc.reg_read(UC_ARM_REG_PC)==symbols["Default_Handler"]
assert read("cpp_data")==0x12345678 and read("cpp_count")==1
assert read("cpp_result")==0xC0DE and read("cpp_stage")==4
print("PASS: poisoned SRAM, data/BSS init, global/local C++ constructors, LIFO destructors and memory functions")
