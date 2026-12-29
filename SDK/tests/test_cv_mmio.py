"""Instruction-level preview check; ADC/DMA and TIM5 are modeled, not measured."""
import pathlib
import struct
import sys
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_SP

image=pathlib.Path(sys.argv[1]).read_bytes()
second_half = "--second-half" in sys.argv
error = "--dma-error" in sys.argv
rt_clock="--rt-clock" in sys.argv
uc=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
uc.mem_map(0x08010000,0x50000); uc.mem_write(0x08010000,image)
uc.mem_map(0x20000000,0x20000)
uc.mem_map(0x40000000,0x40000); uc.mem_map(0xE0000000,0x100000)
sp,entry=struct.unpack_from("<II",image); uc.reg_write(UC_ARM_REG_SP,sp)
cycle=timer=0
dc=False
frames=[]
writes={}
dma_started=False
dma_addr=0
allowed={0x40023800,0x40023808,0x40023820,0x40023824,0x40023830,0x40023840,0x40023844,
         0x40003800,0x4000380c,0xe0001000,0xe0001004,0xe000edfc,0xe000ed08,0xe000ed04,
         0x40012304}
allowed.update(0x40000c00+x for x in (0,0x0c,0x10,0x14,0x24,0x28,0x2c))
allowed.update(0x40012000+x for x in (0,4,8,0x0c,0x10,0x2c,0x30,0x34))
allowed.update(0x40026400+x for x in (8,0x10,0x14,0x18,0x1c,0x20,0x24))
for port in (0x40020000,0x40020400,0x40020800):
    allowed.update(port+x for x in (0,4,8,12,0x18,0x20,0x24))
if rt_clock:allowed.update((0x40023804,0x40007000,0x40023c00))
def word(addr,value):
    uc.mem_write(addr,struct.pack("<I",value))
def rd(uc,access,a,size,value,user):
    global cycle,timer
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
    elif a==0xe0001004: cycle=(cycle+128)&0xffffffff; word(a,cycle)
    elif a==0x40003808: word(a,2)
    elif a in (0x40020010,0x40020410,0x40020810): word(a,0xffff)
    elif a==0x40000c24:
        timer+=50000; word(a,timer&0xffffffff)
    elif a==0x40026400: word(a, (0x08 if error else 0x30) if dma_started else 0)
    elif a==0x40026414 and dma_started: word(a,8 if second_half else 4)
def wr(uc,access,a,size,value,user):
    global dc,dma_started,dma_addr
    if 0x20000000<=a<0x20020000:return
    assert a in allowed,f"unexpected MMIO/flash write {a:#x}"
    writes[a]=value
    if a==0x4002641c:
        assert 0x20000000<=value<=0x2001fff0
        dma_addr=value
    if a==0x40012008 and value&(1<<30):
        assert dma_addr
        assert value == (1<<30)|(1<<9)|(1<<8)|(1<<1)|1, hex(value)
        dma_started=True
        uc.mem_write(dma_addr,struct.pack("<8H",0,1024,2048,4095,4095,2048,1024,0))
    if a==0x40020418:
        if value&(1<<14): dc=True
        if value&(1<<30): dc=False
    if a==0x40003800:
        old=struct.unpack("<I",uc.mem_read(a,4))[0]
        if (old^value)&(1<<11):assert not (old&(1<<6)) and not (value&(1<<6))
    if a==0x4000380c:
        if not dc:
            assert size==1
            frames.append([value,bytearray()])
        elif frames[-1][0]==0x2c:
            assert size==2
            frames[-1][1].extend(struct.pack(">H",value))
        else:
            assert size==1
            frames[-1][1].append(value)
        cr=struct.unpack("<I",uc.mem_read(0x40003800,4))[0]
        assert bool(cr&(1<<11))==(size==2) and cr&(1<<6)
        if error and len(frames)==13 and frames[-1][0]==0x2c and len(frames[-1][1])==240*12*2:
            uc.emu_stop()
        if not error and len(frames)==43 and frames[-1][0]==0x2c and len(frames[-1][1])==(200 if second_half else 100)*20*2:
            uc.emu_stop()
uc.hook_add(UC_HOOK_MEM_READ,rd);uc.hook_add(UC_HOOK_MEM_WRITE,wr)
uc.emu_start(entry,0,count=32000000)
assert dma_started
assert writes[0x40000c28]==(99 if rt_clock else 15) and writes[0x40000c2c]==0xffffffff
assert writes[0x40012034]==4|(6<<5)|(8<<10)|(9<<15)
assert writes[0x40026418]==0x4001204c and writes[0x40026414]==8
assert [f[0] for f in frames[:7]]==[1,0x11,0x3a,0x36,0x21,0x13,0x29]
expected=[(0,0,240,240,0)]
if error:
    expected.append((0,0,240,12,0xf800))
    assert writes[0x40012008]==0 and writes[0x40026410]&1==0
else:
    expected.extend((16,16+i*35,208,24,0x2104) for i in range(4))
    expected.extend([(16,160,208,20,0x2104),(20,162,20,16,0xffff),(24,198,80,30,0x4208),(136,198,80,30,0x4208)])
    if second_half:
        expected.extend([(20,53,100,20,0x07e0),(20,88,150,20,0x07ff),(20,123,200,20,0xf81f)])
    else:
        expected.extend([(20,18,200,20,0xffe0),(20,53,150,20,0x07e0),(20,88,100,20,0x07ff)])
assert len(frames)==7+3*len(expected),len(frames)
for i,(x,y,w,h,color) in enumerate(expected):
    a,b,c=frames[7+3*i:10+3*i]
    assert [a[0],b[0],c[0]]==[0x2a,0x2b,0x2c]
    assert a[1]==struct.pack(">HH",x,x+w-1)
    assert b[1]==struct.pack(">HH",y,y+h-1)
    assert c[1]==struct.pack(">H",color)*(w*h)
print("PASS: modeled DMA fault shutdown" if error else "PASS: modeled ADC/DMA completed " + ("second" if second_half else "first") + " half, TIM5 and CV bars; limited MMIO writes")
