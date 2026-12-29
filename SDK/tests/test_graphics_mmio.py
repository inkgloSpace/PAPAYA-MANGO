"""Instruction-level pixel/geometry model for the foreground display API."""
import pathlib
import struct
import subprocess
import sys
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_SP

elf=pathlib.Path(sys.argv[1]);image=pathlib.Path(sys.argv[2]).read_bytes()
symbols={x[2]:int(x[0],16) for l in subprocess.check_output(["arm-none-eabi-nm","-n",str(elf)],text=True).splitlines() if len(x:=l.split())==3}
hse="--hse" in sys.argv
uc=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
uc.mem_map(0x08010000,0x50000);uc.mem_write(0x08010000,image)
uc.mem_map(0x20000000,0x20000);uc.mem_map(0x40000000,0x40000);uc.mem_map(0xE0000000,0x100000)
sp,entry=struct.unpack_from("<II",image);uc.reg_write(UC_ARM_REG_SP,sp)
cycle=0;dc=False;frames=[];backlight=False;phase=0
allowed={0x40023800,0x40023808,0x40023820,0x40023830,0x40023840,
         0x40003800,0x4000380c,0xe0001000,0xe0001004,0xe000edfc,0xe000ed08,0xe000ed04}
if hse:allowed.update((0x40023804,0x40007000,0x40023c00))
for port in (0x40020000,0x40020400,0x40020800):
    allowed.update(port+x for x in (0,4,8,12,0x18,0x20,0x24))
def word(a,v):uc.mem_write(a,struct.pack("<I",v))
def readword(a):return struct.unpack("<I",uc.mem_read(a,4))[0]
def rd(uc,access,a,size,value,user):
    global cycle
    if a==0x40023800:
        cr=readword(a)&~((1<<17)|(1<<25))
        if cr&(1<<16):cr|=1<<17
        if cr&(1<<24):cr|=1<<25
        word(a,cr|2)
    elif hse and a==0x40023808:
        v=readword(a);word(a,(v&~12)|((v&3)<<2))
    elif hse and a==0x40007004:word(a,1<<14)
    elif a==0xe0001004:cycle=(cycle+32000)&0xffffffff;word(a,cycle)
    elif a==0x40003808:word(a,0 if phase==3 else 2)
def wr(uc,access,a,size,value,user):
    global dc,backlight,phase
    if a==symbols["graphics_phase"]:
        phase=value
        if value in (1,2):assert len(frames)==10
        if value==4:uc.emu_stop()
    if 0x20000000<=a<0x20020000:return
    assert a in allowed,f"unexpected MMIO/flash write at {a:#x}"
    if a==0x40020418:
        if value&(1<<14):dc=True
        if value&(1<<30):dc=False
        if value&(1<<12):backlight=True
        if value&(1<<28):backlight=False
    if a==0x40003800:
        old=struct.unpack("<I",uc.mem_read(a,4))[0]
        if (old^value)&(1<<11):assert not (old&(1<<6)) and not (value&(1<<6))
    if a==0x4000380c:
        assert phase not in (1,3)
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
uc.hook_add(UC_HOOK_MEM_READ,rd);uc.hook_add(UC_HOOK_MEM_WRITE,wr)
uc.emu_start(entry,0,count=16000000)
assert phase==4 and readword(symbols["graphics_errors"])==0 and not backlight
assert [f[0] for f in frames[:7]]==[1,0x11,0x3a,0x36,0x21,0x13,0x29]
pixels=[[0]*240 for _ in range(240)]
assert (len(frames)-7)%3==0
for i in range(7,len(frames),3):
    a,b,c=frames[i:i+3]
    assert [a[0],b[0],c[0]]==[0x2a,0x2b,0x2c]
    x,xe=struct.unpack(">HH",a[1]);y,ye=struct.unpack(">HH",b[1])
    assert 0<=x<=xe<240 and 0<=y<=ye<240
    w=xe-x+1;h=ye-y+1
    vals=struct.unpack(">"+"H"*(w*h),c[1])
    for j in range(h):pixels[y+j][x:xe+1]=vals[j*w:(j+1)*w]
expected=[[0]*240 for _ in range(240)]
def put(x,y,color):expected[y][x]=color
for j,row in enumerate(((0xf800,0x07e0,0x001f),(0xffff,0xffe0,0x07ff))):
    for i,c in enumerate(row):put(2+i,3+j,c)
for j,row in enumerate(("101010101","010101010")):
    for i,c in enumerate(row):put(10+i,3+j,0xabcd if c=="1" else 0x1234)
for j,row in enumerate(("100000001111111111","011111110000000000")):
    for i,c in enumerate(row):
        for dy in range(2):
            for dx in range(2):put(20+i*2+dx,3+j*2+dy,0xf800 if c=="1" else 0x001f)
for j,value in enumerate((0x0e,0x11,0x11,0x1f,0x11,0x11,0x11)):
    for i in range(5):
        if value&(16>>i):put(i,20+j,0xffff)
for j in range(5):
    for i in range(9):
        if j in (0,4) or i in (0,8):put(4+i,40+j,0x7bef)
    put(16,40+j,0x7bef)
for n,(dx,dy) in enumerate(zip((8,3,-3,-8,-8,-3,3,8),(3,8,8,3,-3,-8,-8,-3))):
    x=16+25*n;y=70;major=max(abs(dx),abs(dy));minor=min(abs(dx),abs(dy))
    for i in range(major+1):
        q=(i*minor+(major-1)//2)//major
        px=i if abs(dx)>=abs(dy) else q;py=i if abs(dy)>abs(dx) else q
        put(x+(px if dx>0 else -px),y+(py if dy>0 else -py),0x07e0)
for y in range(30,33):
    for x in range(4,7):put(x,y,0xabcd)
for j,row in enumerate(((0xf800,0x07e0,0x001f),(0xffff,0xffe0,0x07ff))):
    for i,c in enumerate(row):put(12+i,30+j,c)
for x in range(5,26):put(x,100,0xf800)
for y in range(100,106):put(1,y,0xf800)
put(239,239,0xf800)
assert pixels==expected,"pixel mismatch"
print("PASS: graphics pixels, padded strides, custom font, scale, eight line octants, bounds and SPI fault shutdown")
