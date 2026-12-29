"""Optional instruction-level USART1 model; does not model actual IRQ delivery/timing."""
import pathlib
import struct
import subprocess
import sys
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_PC, UC_ARM_REG_PRIMASK
elf=pathlib.Path(sys.argv[1]); image=pathlib.Path(sys.argv[2]).read_bytes()
nm=sys.argv[3] if len(sys.argv)>3 and not sys.argv[3].startswith("--") else "arm-none-eabi-nm"
symbols={x[2]:int(x[0],16) for l in subprocess.check_output([nm,"-n",str(elf)],text=True).splitlines() if len(x:=l.split())==3}
assert struct.unpack_from("<I",image,(16+37)*4)[0]==symbols["USART1_IRQHandler"]|1
rt_clock="--rt-clock" in sys.argv
uc=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
uc.mem_map(0x08010000,0x50000);uc.mem_write(0x08010000,image)
uc.mem_map(0x20000000,0x20000);uc.mem_map(0x40000000,0x40000);uc.mem_map(0xE0000000,0x100000)
sentinel=0x0805ff00
out=0x20018000
cycle=timer=0
sr,rx_byte=0xc0,0
tx=[]
writes={}
allowed={0x40023800,0x40023808,0x40023830,0x40023840,0x40023844,0x40023820,0x40023824,
         0xe0001000,0xe0001004,0xe000edfc,0xe000e104,0xe000e184,0xe000e284,0xe000e425}
allowed.update(0x40000c00+x for x in (0,0xc,0x10,0x14,0x24,0x28,0x2c))
allowed.update(0x40011000+x for x in (0,4,8,12,16,20))
allowed.update(0x40020000+x for x in (0,4,8,12,0x18,0x20,0x24))
if rt_clock:allowed.update((0x40023804,0x40007000,0x40023c00))
def word(a,v):uc.mem_write(a,struct.pack("<I",v))
def rd(uc,access,a,size,value,user):
    global cycle,timer,sr
    if a==0x40023800:
        cr=struct.unpack("<I",uc.mem_read(a,4))[0]
        if rt_clock:
            cr&=~((1<<17)|(1<<25))
            if cr&(1<<16):cr|=1<<17
            if cr&(1<<24):cr|=1<<25
        word(a,cr|2)
    elif rt_clock and a==0x40023808:
        cfgr=struct.unpack("<I",uc.mem_read(a,4))[0]
        word(a,(cfgr&~12)|((cfgr&3)<<2))
    elif rt_clock and a==0x40007004:word(a,1<<14)
    elif a==0xe0001004:cycle+=128;word(a,cycle&0xffffffff)
    elif a==0x40000c24:timer+=320;word(a,timer&0xffffffff)
    elif a==0x40011000:word(a,sr)
    elif a==0x40011004:word(a,rx_byte);sr&=~0x2f
def wr(uc,access,a,size,value,user):
    if 0x20000000<=a<0x20020000:return
    assert a in allowed,f"unexpected write {a:#x}"
    writes[a]=value
    if a==0x40011004:tx.append(value&255)
uc.hook_add(UC_HOOK_MEM_READ,rd);uc.hook_add(UC_HOOK_MEM_WRITE,wr)
def call(name,*args):
    uc.reg_write(UC_ARM_REG_SP,0x20020000)
    uc.reg_write(UC_ARM_REG_LR,sentinel|1)
    for reg,v in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2),args):uc.reg_write(reg,v)
    uc.emu_start(symbols[name]|1,sentinel,count=500000)
    assert uc.reg_read(UC_ARM_REG_PC)==sentinel,name
    return uc.reg_read(UC_ARM_REG_R0)
def receive(v,status=0x20):
    global sr,rx_byte
    sr=status;rx_byte=v
    call("USART1_IRQHandler")
def read(status,d1,d2,n):
    assert call("papaya_midi_read",out)==0
    _,s,a,b,c=struct.unpack("<IBBBB",uc.mem_read(out,8))
    assert (s,a,b,c)==(status,d1,d2,n)
assert call("papaya_platform_init")==0
assert call("papaya_time_init")==0
uc.reg_write(UC_ARM_REG_PRIMASK,1)
assert call("papaya_midi_init")==0
assert uc.reg_read(UC_ARM_REG_PRIMASK)==1
uc.reg_write(UC_ARM_REG_PRIMASK,0)
assert writes[0x40011008]==(3200 if rt_clock else 512)
assert writes[0x40000c28]==(99 if rt_clock else 15)
assert writes[0x4001100c]==0x202c and writes[0x40011014]==1
assert writes[0xe000e104]==1<<5 and writes[0xe000e425]==0x80
for v in (0x90,60,0xf8,100,61,0):receive(v)
read(0xf8,0,0,0);read(0x90,60,100,2);read(0x90,61,0,2)
assert call("papaya_midi_read",out)==4
# Queue whole messages and reject unsupported/data-out-of-range.
assert call("papaya_midi_send",0x90,60,100)==0
assert call("papaya_midi_send",0xf8,0,0)==0
assert call("papaya_midi_send",0x80,60,0)==0
assert call("papaya_midi_send",0xf0,0,0)==1
assert call("papaya_midi_send",0x90,128,0)==1
assert call("papaya_midi_stop")==4
for _ in range(8):sr=0x80;call("USART1_IRQHandler")
assert tx==[0x90,60,100,0xf8,0x80,60,0]
assert not (writes[0x4001100c]&0x80)
# Loss must invalidate running status and discard stale data.
receive(42,0x28)
assert call("papaya_midi_read",out)==5
receive(64);receive(100)
assert call("papaya_midi_read",out)==4
for v in (0xb0,1,127):receive(v)
read(0xb0,1,127,2)
for i in range(129):receive(i&127)
assert call("papaya_midi_read",out)==5
assert call("papaya_midi_stats",out)==0
received,lost,errors,sent,rejected=struct.unpack("<5I",uc.mem_read(out,20))
assert (received,lost,errors,sent,rejected)==(140,2,1,7,0),(received,lost,errors,sent,rejected)
sr=0x80
assert call("papaya_midi_stop")==4
sr=0xc0
assert call("papaya_midi_stop")==0
assert writes[0x4001100c]==0 and writes[0x40011014]==0
assert call("papaya_midi_read",out)==2
assert call("papaya_midi_init")==0
assert uc.reg_read(UC_ARM_REG_PRIMASK)==0
print("PASS: modeled USART1 vector, configuration, RX/running status, TX order, error recovery, overflow and stop")
