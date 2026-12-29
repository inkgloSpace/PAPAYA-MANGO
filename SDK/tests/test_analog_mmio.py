"""Instruction-level SPI1/NOR/DAC model. No electrical timing or voltage claims."""
import pathlib
import struct
import subprocess
import sys
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_PC

elf=pathlib.Path(sys.argv[1]); image=pathlib.Path(sys.argv[2]).read_bytes()
flash=pathlib.Path(sys.argv[3]).read_bytes()
nm=sys.argv[4] if len(sys.argv)>4 else "arm-none-eabi-nm"
missing="--missing" in sys.argv
if missing: flash=bytes([255])*len(flash)
symbols={x[2]:int(x[0],16) for l in subprocess.check_output([nm,"-n",str(elf)],text=True).splitlines() if len(x:=l.split())==3}
uc=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
uc.mem_map(0x08010000,0x50000);uc.mem_write(0x08010000,image)
uc.mem_map(0x20000000,0x20000);uc.mem_map(0x40000000,0x40000);uc.mem_map(0xE0000000,0x100000)
sentinel=0x0805ff00;out=0x20018000
cycles=0;spi_in=0;command=None;addr=0;phase=0
nor=False;selected=set();staged=[];frames=[];commands=[]
fault=False;after_fault_words=0
allowed={0x40023800,0x40023808,0x40023824,0x40023830,0x40023844,
         0x40013000,0x4001300c,0xe0001000,0xe0001004,0xe000edfc}
for port in (0x40020000,0x40020400,0x40020800):
    allowed.update(port+x for x in (0,4,8,12,0x18,0x20,0x24))
def word(a,v):uc.mem_write(a,struct.pack("<I",v))
def rd(uc,access,a,size,value,user):
    global cycles
    if a==0x40023800:word(a,struct.unpack("<I",uc.mem_read(a,4))[0]|2)
    elif a==0xe0001004:cycles+=128;word(a,cycles&0xffffffff)
    elif a==0x40013008:word(a,0 if fault and after_fault_words>=2 else 3)
    elif a==0x4001300c:word(a,spi_in)
def wr(uc,access,a,size,value,user):
    global nor,command,addr,phase,spi_in,after_fault_words
    if 0x20000000<=a<0x20020000:return
    assert a in allowed,f"unexpected MMIO/flash write {a:#x}"
    if a==0x40020818:
        if value&(1<<13):nor=False
        if value&(1<<29):
            assert not selected
            nor=True;command=None;phase=0;addr=0
    if a==0x40020418:
        for pin in (2,5,6,7):
            if value&(1<<pin):selected.discard(pin)
            if value&(1<<(pin+16)):
                assert not nor and not selected
                selected.add(pin)
        if value&(1<<10):
            assert not selected and not nor and len(staged)==8
            frames.append(staged.copy());staged.clear()
    if a==0x40013000 and value==0:
        # peripheral reset/reconfigure discards incomplete staged model writes
        staged.clear()
    if a==0x40023824 and value&(1<<12):
        staged.clear()
    if a==0x4001300c:
        if nor:
            assert size==1 and not selected
            if command is None:
                command=value;assert command in (0x9f,0x05,0x03),hex(command)
                commands.append(command);spi_in=0
            elif command==0x9f:
                spi_in=(0xef,0x40,0x18)[phase];phase+=1
            elif command==0x05:spi_in=0
            elif phase<3:
                addr=(addr<<8)|(value&255);phase+=1;spi_in=0
            else:
                assert 0<=addr<len(flash)
                spi_in=flash[addr];addr+=1
        else:
            assert len(selected)==1 and size==2
            pin=next(iter(selected));staged.append((pin,value))
            after_fault_words+=1;spi_in=0
uc.hook_add(UC_HOOK_MEM_READ,rd);uc.hook_add(UC_HOOK_MEM_WRITE,wr)
def call(name,*args):
    uc.reg_write(UC_ARM_REG_SP,0x20020000);uc.reg_write(UC_ARM_REG_LR,sentinel|1)
    for reg,v in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2),args):uc.reg_write(reg,v)
    uc.emu_start(symbols[name]|1,sentinel,count=5000000)
    assert uc.reg_read(UC_ARM_REG_PC)==sentinel,name
    return uc.reg_read(UC_ARM_REG_R0)
assert call("papaya_platform_init")==0
r=call("papaya_calibration_load")
assert commands and set(commands)<=set((0x9f,5,3)) and not frames
if missing:
    assert r==6 and call("papaya_dac_init",out)==2 and not frames
    print("PASS: missing calibration blocks DAC activation")
    sys.exit(0)
assert r==0
assert call("papaya_calibration_info",out)==0
assert uc.mem_read(out,4)==bytes([255,15,255,15])
assert call("papaya_calibration_input_mv",0,2250,out)==0
assert struct.unpack("<i",uc.mem_read(out,4))[0]==0
uc.mem_write(out,bytes(32)) # 8 ranges 0..5V
assert call("papaya_dac_init",out)==0
def expected(first=2900):
    return [(pin,(0x9000 if i%2 else 0x1000)|(first if i==0 else 2900-i)) for i,pin in enumerate((2,2,5,5,6,6,7,7))]
assert frames==[expected()]
uc.mem_write(out,struct.pack("<8i",1000,0,0,0,0,0,0,0))
assert call("papaya_dac_write",out)==0 and frames[-1]==expected(2720)
uc.mem_write(out,struct.pack("<8i",0,0,0,0,0,0,0,6000))
assert call("papaya_dac_write",out)==1 and len(frames)==2
assert call("papaya_dac_zero")==0 and frames[-1]==expected()
# Simulated transaction failure after two staged words: no LDAC pulse.
fault=True;after_fault_words=0
assert call("papaya_dac_zero")==5 and len(frames)==3 and not nor and not selected
assert call("papaya_dac_zero")==2
fault=False;after_fault_words=0
uc.mem_write(out,bytes(32))
assert call("papaya_dac_init",out)==0 and frames[-1]==expected() and len(frames)==4
assert call("papaya_calibration_load")==0 # cached; no NOR transfer during DAC mode
print("PASS: read-only commands, calibrated frame, range rejection, partial-transaction no latch, zero recovery")
