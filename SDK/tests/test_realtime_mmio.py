"""Instruction-level clock/TIM2/TIM5 and SPI1 frame model; not a timing benchmark."""
import pathlib
import struct
import subprocess
import sys
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE, UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_PC, UC_ARM_REG_PRIMASK

elf=pathlib.Path(sys.argv[1]); image=pathlib.Path(sys.argv[2]).read_bytes()
flash=pathlib.Path(sys.argv[3]).read_bytes()
nm=sys.argv[4] if len(sys.argv)>4 and not sys.argv[4].startswith("--") else "arm-none-eabi-nm"
symbols={x[2]:int(x[0],16) for l in subprocess.check_output([nm,"-n",str(elf)],text=True).splitlines() if len(x:=l.split())==3}
assert struct.unpack_from("<I",image,(16+28)*4)[0]==symbols["TIM2_IRQHandler"]|1
assert struct.unpack_from("<I",image,(16+29)*4)[0]==symbols["TIM3_IRQHandler"]|1
uc=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
uc.mem_map(0x08010000,0x50000);uc.mem_write(0x08010000,image)
uc.mem_map(0x20000000,0x20000);uc.mem_map(0x40000000,0x40000);uc.mem_map(0xE0000000,0x100000)
sentinel=0x0805ff00;out=0x20018000
cycles=0;spi_in=0;command=None;addr=0;phase=0
nor=False;selected=set();staged=[];frames=[];commands=[]
fault=False;after_fault_words=0
timer_us=0;manual_time=False;hse_failure=False
rt_clock="--hsi" not in sys.argv
core=100000000 if rt_clock else 16000000
cycles_per_us=core//1000000
period=0;boundary_sim=0;ref_sim=0;overrun_probe=False;preempt_once=False;rollover_once=False
allowed={0x40023800,0x40023808,0x40023824,0x40023830,0x40023844,
         0x40013000,0x4001300c,0xe0001000,0xe0001004,0xe000edfc,
         0x40023804,0x40023840,0x40023820,0x40007000,0x40023c00,
         0xe000e100,0xe000e180,0xe000e280,0xe000e41c,0xe000ed04}
for timer in (0x40000000,0x40000c00):
    allowed.update(timer+x for x in (0,12,16,20,36,40,44))
for port in (0x40020000,0x40020400,0x40020800):
    allowed.update(port+x for x in (0,4,8,12,0x18,0x20,0x24))
def word(a,v):uc.mem_write(a,struct.pack("<I",v))
def readword(a):return struct.unpack("<I",uc.mem_read(a,4))[0]
def rd(uc,access,a,size,value,user):
    global cycles,timer_us,preempt_once,rollover_once,boundary_sim,ref_sim
    if a==0x40023800:
        cr=readword(a)&~((1<<1)|(1<<17)|(1<<25))
        if cr&1:cr|=2
        if cr&(1<<16) and not hse_failure:cr|=1<<17
        if cr&(1<<24):cr|=1<<25
        word(a,cr)
    elif a==0x40023808:
        cfgr=readword(a)
        word(a,(cfgr&~12)|((cfgr&3)<<2))
    elif a==0x40007004:word(a,1<<14)
    elif a==0xe0001004:cycles+=10;word(a,cycles&0xffffffff)
    elif a==0x40000024 and preempt_once:
        preempt_once=False
        if not uc.reg_read(UC_ARM_REG_PRIMASK):
            elapsed=period*3//5
            cycles=(cycles+elapsed)&0xffffffff
            word(a,readword(a)+elapsed)
            timer_us=(timer_us+elapsed//cycles_per_us)&0xffffffff
    elif a==0x40000024 and rollover_once:
        rollover_once=False
        # Timer update crosses DWT/CNT read pair even with IRQs masked.
        boundary_sim=(boundary_sim+period)&0xffffffff
        ref_sim+=period
        cycles=(boundary_sim+10)&0xffffffff
        timer_us=(ref_sim//cycles_per_us)&0xffffffff
        word(a,20);word(0x40000010,1)
    elif a==0x40000c24:
        if not manual_time:timer_us+=1
        word(a,timer_us&0xffffffff)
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
def slow_callback(uc,address,size,user):
    global cycles
    if overrun_probe and address==symbols["timer_only"]:
        cycles=(cycles+period)&0xffffffff
        word(0x40000010,1)
uc.hook_add(UC_HOOK_CODE,slow_callback,begin=symbols["timer_only"],end=symbols["timer_only"])
def call(name,*args):
    uc.reg_write(UC_ARM_REG_SP,0x20020000);uc.reg_write(UC_ARM_REG_LR,sentinel|1)
    for reg,v in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),args):uc.reg_write(reg,v)
    uc.emu_start(symbols[name]|1,sentinel,count=8000000)
    assert uc.reg_read(UC_ARM_REG_PC)==sentinel,name
    return uc.reg_read(UC_ARM_REG_R0)


assert call("papaya_platform_init")==0
assert call("papaya_core_hz")==core
if rt_clock:
    assert readword(0x40023804)==25|(200<<6)|(1<<22)|(5<<24)
    assert readword(0x40023808)&0xfc0c==0x1008
    assert readword(0x40023c00)&7==3
    assert readword(0x40007000)&0xc000==0xc000
# Timer and custom IRQ work independently of DAC and TIM5.
call("TIM3_IRQHandler")
assert readword(symbols["custom_irq_count"])==1
manual_time=True
timer_us=0xfffffff0
cycles=0xffffff00
def start(rate,cb="timer_only",priority=7):
    global period,boundary_sim,ref_sim
    period=core//rate
    assert call("papaya_timer_start",period,priority,symbols[cb]|1,0)==0
    boundary_sim=readword(symbols["boundary"])
    ref_sim=timer_us*cycles_per_us
    assert readword(0x40000028)==0 and readword(0x4000002c)==period-1
    assert readword(0x40000000)==1 and readword(0x4000000c)==1
    assert uc.mem_read(0xe000e41c,1)[0]==priority<<4
def tick(periods=1,entry=100):
    global cycles,timer_us,boundary_sim,ref_sim
    boundary_sim=(boundary_sim+periods*period)&0xffffffff
    ref_sim+=periods*period
    # rd hook increments DWT by 10 on each read.
    cycles=(boundary_sim+entry-10)&0xffffffff
    timer_us=((ref_sim+entry)//cycles_per_us)&0xffffffff
    word(0x40000024,entry)
    word(0x40000010,1)
    call("TIM2_IRQHandler")
    timer_us=(ref_sim//cycles_per_us)&0xffffffff
def stats():
    assert call("papaya_timer_stats",out+128)==0
    return struct.unpack("<6I2B",uc.mem_read(out+128,26))
assert call("papaya_timer_start",0,2,symbols["timer_only"]|1,0)==1
assert call("papaya_timer_start",10000,16,symbols["timer_only"]|1,0)==1
for rate in (1000,10000,20000,44100,48000):
    start(rate)
    tick();tick(periods=3,entry=12)
    assert stats()[:3]==(2,2,0) and stats()[-2:]==(1,0)
    obs=struct.unpack("<4I",uc.mem_read(symbols["observed_tick"],16))
    assert obs[:2]==(3,3)
    assert call("papaya_timer_stop")==0
# A late callback is reported, not forcibly stopped by the helper.
uc.reg_write(UC_ARM_REG_PRIMASK,1)
start(10000)
assert uc.reg_read(UC_ARM_REG_PRIMASK)==1
overrun_probe=True
tick()
overrun_probe=False
assert stats()[:3]==(1,0,1) and stats()[-2:]==(1,0)
assert call("papaya_timer_stop")==0
uc.reg_write(UC_ARM_REG_PRIMASK,0)
assert not frames and not commands
# Optional reference can be enabled separately.
manual_time=False
assert call("papaya_time_init")==0
assert readword(0x40000c28)==cycles_per_us-1 and readword(0x40000c2c)==0xffffffff
assert call("papaya_calibration_load")==0
assert commands and set(commands)<=set((0x9f,5,3)) and not frames
uc.mem_write(out,bytes(32))
assert call("papaya_dac_init",out)==0
assert readword(0x40013000)&0x38==(0x10 if rt_clock else 0)
def expected(first=2900):
    return [(pin,(0x9000 if i%2 else 0x1000)|(first if i==0 else 2900-i)) for i,pin in enumerate((2,2,5,5,6,6,7,7))]
assert frames==[expected()]
# Compare optimized curve encoding with regular conversion on real ARM instructions.
curve_addr=out+512
assert call("papaya_dac_prepare_curve",0,curve_addr)==0
for mv in (0,1,83,1000,1234,4999,5000):
    assert call("papaya_dac_encode",0,mv,out+448)==0
    assert call("papaya_dac_curve_encode",curve_addr,mv,out+450)==0
    assert uc.mem_read(out+448,2)==uc.mem_read(out+450,2)
assert call("papaya_dac_curve_encode",curve_addr,5001,out+450)==1
def instruction_count(name,*args):
    count=[0]
    def count_instruction(uc,address,size,user):count[0]+=1
    hook=uc.hook_add(UC_HOOK_CODE,count_instruction)
    try:assert call(name,*args)==0
    finally:uc.hook_del(hook)
    return count[0]
regular=instruction_count("papaya_dac_encode",0,1234,out+448)
cached=instruction_count("papaya_dac_curve_encode",curve_addr,1234,out+450)
assert cached<regular,(regular,cached)
print(f"PASS: cached DAC exact code; {regular} -> {cached} ARM instructions (model, not cycles)")

# Caller-owned frames and raw resolution, no timer needed.
uc.mem_write(out,struct.pack("<8i",1000,0,0,0,0,0,0,0))
assert call("papaya_dac_encode_frame",out,out+64)==0
assert struct.unpack("<H",uc.mem_read(out+64,2))[0]==2720
assert call("papaya_dac_write_codes",out+64)==0 and frames[-1]==expected(2720)
uc.mem_write(out+64,struct.pack("<8H",0,1,2,3,4092,4093,4094,4095))
assert call("papaya_dac_write_codes",out+64)==0
assert [w&4095 for _,w in frames[-1]]==[0,1,2,3,4092,4093,4094,4095]
n=len(frames)
uc.mem_write(out+64,struct.pack("<8H",4096,0,0,0,0,0,0,0))
assert call("papaya_dac_write_codes",out+64)==1 and len(frames)==n
uc.mem_write(out,struct.pack("<8i",6000,0,0,0,0,0,0,0))
assert call("papaya_dac_encode_frame",out,out+64)==1
assert struct.unpack("<H",uc.mem_read(out+64,2))[0]==4096
uc.mem_write(out,struct.pack("<8i",0,0,0,0,0,0,0,0))
assert call("papaya_dac_encode_frame",out,symbols["frames"])==0
uc.mem_write(out,struct.pack("<8i",1000,0,0,0,0,0,0,0))
assert call("papaya_dac_encode_frame",out,symbols["frames"]+16)==0
assert call("papaya_dac_write_codes_until",symbols["frames"],(cycles+10000)&0xffffffff)==2
manual_time=True
timer_us=0xfffffff0
cycles=0xffffff00
def arm(rate):
    assert call("papaya_dac_acquire")==0
    assert call("papaya_dac_zero")==4
    assert call("papaya_dac_write_codes",symbols["frames"])==4
    assert call("papaya_dac_acquire")==4
    word(symbols["phase"],0)
    start(rate,"render",2)
def disarm():
    assert call("papaya_timer_stop")==0
    assert call("papaya_dac_release")==0
arm(10000)
tick()
assert frames[-1]==expected(2720)
word(symbols["phase"],2500)
tick()
assert frames[-1]==expected()
n=len(frames)
tick(periods=3)
assert stats()[:3]==(3,2,0) and stats()[-2:]==(0,0)
assert len(frames)==n
assert call("papaya_dac_zero")==4
disarm();assert call("papaya_dac_zero")==0
# Independent deadline writer, short deadline does not touch the bus.
assert call("papaya_dac_acquire")==0
n=len(frames)
assert call("papaya_dac_write_codes_until",symbols["frames"],(cycles+100)&0xffffffff)==3
assert len(frames)==n
assert call("papaya_dac_release")==0
# Transfer timeout mid-frame: never latch a partial frame.
arm(10000);after_fault_words=0;fault=True
n=len(frames);tick()
assert len(frames)==n and not selected and not nor and stats()[-2:]==(0,0)
disarm();assert call("papaya_dac_zero")==2
fault=False
uc.mem_write(out,bytes(32))
assert call("papaya_dac_init",out)==0 and frames[-1]==expected()
# Optional TIM5 monitor detects long service gaps before DWT ambiguity.
start(1000)
ref_sim+=0x80000000+cycles_per_us*100
tick()
assert stats()[-2:]==(0,1)
assert call("papaya_timer_stop")==0
# The new bounded snapshot must exclude IRQ preemption and retry rollover.
start(20000)
preempt_once=True
tick(entry=100)
assert not preempt_once and stats()[:3]==(1,0,0) and stats()[-2:]==(1,0)
rollover_once=True
tick(entry=period-10)
assert not rollover_once and stats()[:3]==(2,1,0) and stats()[-2:]==(1,0)
assert call("papaya_timer_stop")==0
# Longest supported period with TIM5 enabled; reject unsafe half-wrap edge up front.
assert call("papaya_timer_start",0x7fffffff,7,symbols["timer_only"]|1,0)==1
period=0x7fff0000
assert call("papaya_timer_start",period,7,symbols["timer_only"]|1,0)==0
boundary_sim=readword(symbols["boundary"])
ref_sim=timer_us*cycles_per_us
tick(entry=0)
assert stats()[:3]==(1,0,0) and stats()[-2:]==(1,0)
assert call("papaya_timer_stop")==0
if rt_clock:
    word(symbols["ready"],0)
    hse_failure=True
    assert call("papaya_platform_init")==3 and call("papaya_core_hz")==0
print("PASS:",core,"Hz profile, independent timer at five rates, custom IRQ, full 12-bit frames, deadline/ownership and recovery")
