"""Optional ARM instruction-level MMIO model, requires Unicorn.
Models only HSI, DWT, GPIO inputs and successful SPI2 transmission, not hardware timing.
Checks display command stream and limits writes to the preview peripheral allowlist.
"""
import pathlib
import struct
import sys
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_SP
image=pathlib.Path(sys.argv[1]).read_bytes()
uc=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
uc.mem_map(0x08010000,0x50000); uc.mem_write(0x08010000,image)
uc.mem_map(0x20000000,0x20000)
uc.mem_map(0x40000000,0x40000); uc.mem_map(0xE0000000,0x100000)
sp,entry=struct.unpack_from("<II",image); uc.reg_write(UC_ARM_REG_SP,sp)
cycle=0
dc=False
frames=[]
allowed={0x40023800,0x40023808,0x40023820,0x40023830,0x40023840,
         0x40003800,0x4000380c,0xe0001000,0xe0001004,0xe000edfc,0xe000ed08,0xe000ed04}
for port in (0x40020000,0x40020400,0x40020800):
    allowed.update(port+x for x in (0,4,8,12,0x18,0x20,0x24))
def word(addr,value):
    uc.mem_write(addr,struct.pack("<I",value))
def rd(uc,access,a,size,value,user):
    global cycle
    if a==0x40023800:
        word(a,struct.unpack("<I",uc.mem_read(a,4))[0]|2)
    elif a==0xe0001004:
        cycle=(cycle+32000)&0xffffffff; word(a,cycle)
    elif a==0x40003808: word(a,2)
    elif a in (0x40020010,0x40020410,0x40020810): word(a,0xffff)
def wr(uc,access,a,size,value,user):
    global dc
    if 0x20000000<=a<0x20020000: return
    assert a in allowed, f"unexpected MMIO/flash write at {a:#x}"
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
uc.hook_add(UC_HOOK_MEM_READ,rd)
uc.hook_add(UC_HOOK_MEM_WRITE,wr)
# Stop after the final pixel; instruction limit also guards stalled models.
def last_write(uc,access,a,size,value,user):
    if a==0x4000380c and len(frames)==31 and frames[-1][0]==0x2c and len(frames[-1][1])==80*56*2:
        uc.emu_stop()
uc.hook_add(UC_HOOK_MEM_WRITE,last_write)
uc.emu_start(entry,0,count=12000000)
assert [f[0] for f in frames[:7]]==[1,0x11,0x3a,0x36,0x21,0x13,0x29]
assert frames[2][1]==b"\x55" and frames[3][1]==b"\x08"
expected=[(0,0,240,240,0),(12,16,68,30,0xf800),(86,16,68,30,0x07e0),(160,16,68,30,0x001f),
          (16,84,208,32,0x2104),(20,88,20,24,0xffff),(24,160,80,56,0x4208),(136,160,80,56,0x4208)]
assert len(frames)==7+3*len(expected), len(frames)
for i,(x,y,w,h,color) in enumerate(expected):
    a,b,c=frames[7+3*i:10+3*i]
    assert [a[0],b[0],c[0]]==[0x2a,0x2b,0x2c]
    assert a[1]==struct.pack(">HH",x,x+w-1)
    assert b[1]==struct.pack(">HH",y,y+h-1)
    assert c[1]==struct.pack(">H",color)*(w*h)
print("PASS: modeled ARM startup + 8 display rectangles; MMIO writes restricted to clock, GPIO, SPI2, DWT and VTOR")
