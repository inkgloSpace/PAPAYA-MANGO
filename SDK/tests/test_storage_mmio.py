"""Run actual ARM SDK storage API and SPI1 commands against a NOR model."""
import pathlib,struct,subprocess,sys,zlib
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE
from unicorn.arm_const import UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_PC,UC_ARM_REG_XPSR
elf=pathlib.Path(sys.argv[1]); image=elf.with_suffix(".bin").read_bytes(); package=elf.with_suffix(".papaya").read_bytes()
cal=pathlib.Path(sys.argv[2]).read_bytes()
manifest=next(package[i+32:i+288] for i in range(0,len(package),512) if struct.unpack_from("<I",package,i+12)[0]==0x0805ff00)
symbols={x[2]:int(x[0],16) for l in subprocess.check_output(["arm-none-eabi-nm","-n",str(elf)],text=True).splitlines() if len(x:=l.split())==3}
uc=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
uc.mem_map(0x08010000,0x50000);uc.mem_write(0x08010000,image);uc.mem_write(0x0805ff00,manifest)
uc.mem_map(0x20000000,0x20000);uc.mem_map(0x40000000,0x40000);uc.mem_map(0xE0000000,0x100000)
BASE,END=0xf17000,0xffe000
flash=bytearray(b"\xff"*0x1000000);flash[:len(cal)]=cal
# Preformatted blank directory, from normative PSB2 format. The full erased
# initialization and torn writes are exercised by the common C engine tests.
header=bytearray(b"\xff"*256);header[:60]=bytes(60)
struct.pack_into("<4sHHIIII",header,0,b"PSB2",2,256,1,0,0,END-BASE)
struct.pack_into("<I",header,56,zlib.crc32(header[:56]));header[60:64]=bytes(4)
flash[BASE:BASE+256]=header
before=bytes(flash[:BASE]),bytes(flash[END:])
sentinel=0x0805fef0;out=0x20018000
cycles=spi_in=address=phase=0
command=None;selected=set();nor=False;wel=False;pending=[];frames=[];staged=[];writes=[]
def word(a,v):uc.mem_write(a,struct.pack("<I",v))
def rd(uc,access,a,size,value,user):
    global cycles
    if a==0x40023800:word(a,struct.unpack("<I",uc.mem_read(a,4))[0]|2)
    elif a==0xe0001004:cycles+=128;word(a,cycles&0xffffffff)
    elif a==0x40013008:word(a,3)
    elif a==0x4001300c:word(a,spi_in)
def finish():
    global wel
    if command==6:wel=True
    if command==2:
        assert wel and pending and BASE<=address<END and len(pending)<=256-address%256 and address+len(pending)<=END
        for i,v in enumerate(pending):assert flash[address+i]&v==v;flash[address+i]&=v
        writes.append((2,address,len(pending)));wel=False
    if command==0x20:
        assert wel and BASE<=address<END and address%4096==0 and address+4096<=END
        flash[address:address+4096]=b"\xff"*4096;writes.append((0x20,address,4096));wel=False
def wr(uc,access,a,size,value,user):
    global spi_in,address,phase,command,nor,pending
    if a==0x40020818:
        if value&(1<<13):
            if nor:finish()
            nor=False
        if value&(1<<29):
            assert not selected and not nor
            nor=True;command=None;phase=address=0;pending=[]
    elif a==0x40020418:
        for pin in (2,5,6,7):
            if value&(1<<pin):selected.discard(pin)
            if value&(1<<(pin+16)):
                assert not nor and not selected;selected.add(pin)
        if value&(1<<10):
            assert len(staged)==8 and not selected and not nor
            frames.append(staged.copy());staged.clear()
    elif a==0x40013000 and value==0:staged.clear()
    elif a==0x40023824 and value&(1<<12):staged.clear()
    elif a==0x4001300c:
        if nor:
            assert size==1 and not selected
            if command is None:
                command=value;assert command in (2,3,5,6,0x20,0x9f),hex(command);spi_in=0
            elif command==0x9f:spi_in=(0xef,0x40,0x18)[phase];phase+=1
            elif command==5:spi_in=2 if wel else 0
            elif phase<3:address=(address<<8)|(value&255);phase+=1;spi_in=0
            elif command==3:
                assert address<len(flash);spi_in=flash[address];address+=1
            elif command==2:pending.append(value);spi_in=0
            else:raise AssertionError(hex(command))
        else:
            assert len(selected)==1 and size==2
            staged.append(value);spi_in=0
uc.hook_add(UC_HOOK_MEM_READ,rd);uc.hook_add(UC_HOOK_MEM_WRITE,wr)
def call(name,*args):
    sp=0x2001ffc0
    # Independent foreground C call; clear stale model IT/exception state.
    uc.reg_write(UC_ARM_REG_XPSR,1<<24)
    uc.reg_write(UC_ARM_REG_SP,sp);uc.reg_write(UC_ARM_REG_LR,sentinel|1)
    for reg,v in zip((UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3),args):uc.reg_write(reg,v)
    for i,v in enumerate(args[4:]):word(sp+i*4,v)
    try:uc.emu_start(symbols[name]|1,sentinel,count=80000000)
    except Exception:
        print(name,hex(uc.reg_read(UC_ARM_REG_PC)),hex(uc.reg_read(UC_ARM_REG_LR)),hex(uc.reg_read(UC_ARM_REG_SP)));raise
    assert uc.reg_read(UC_ARM_REG_PC)==sentinel,name
    return uc.reg_read(UC_ARM_REG_R0)
assert call("papaya_platform_init")==0
assert call("papaya_calibration_load")==0
uc.mem_write(out,bytes(32));assert call("papaya_dac_init",out)==0
assert call("papaya_storage_open")==6 # BUSY while DAC owns bus
assert call("papaya_dac_acquire")==0
assert call("papaya_dac_stop")==4 # BUSY real-time owner
assert call("papaya_dac_release")==0 and call("papaya_dac_stop")==0
assert len(frames)==2 and frames[0]==frames[1] # calibrated zero before release
bad=bytearray(manifest);bad[140]^=1;uc.mem_write(0x0805ff00,bytes(bad))
assert call("papaya_storage_open")==7 and not writes
uc.mem_write(0x0805ff00,manifest)
assert call("papaya_storage_open")==0
assert call("papaya_dac_init",out)==4 # BUSY while flash session owns bus
assert call("spi1_store_program",0,END-BASE-1,out,2)==0
assert call("spi1_store_erase",0,END-BASE)==0
assert not writes
uc.mem_write(out+64,b"Test name\0");uc.mem_write(out+128,b"test payload")
assert call("papaya_storage_save",7,3,out+64,out+128,12)==0
assert call("papaya_storage_load",7,out+256,11,out+512)==8
assert call("papaya_storage_load",7,out+256,12,out+512)==0
assert bytes(uc.mem_read(out+256,12))==b"test payload"
assert struct.unpack("<III",uc.mem_read(out+512,12))==(7,3,12)
assert call("papaya_storage_list",0,out+512)==0
assert call("papaya_storage_close")==0
assert call("papaya_dac_init",out)==0 and call("papaya_dac_stop")==0
assert call("papaya_storage_open")==0
assert call("papaya_storage_info",7,out+512)==0 and call("papaya_storage_delete",7)==0
assert call("papaya_storage_info",7,out+512)==1
assert call("papaya_storage_close")==0
assert bytes(flash[:BASE])==before[0] and bytes(flash[END:])==before[1] and writes
print("PASS SDK storage ARM/MMIO: identity, DAC ownership/zero/resume, NOR commands, bounds, save/load/list/delete, protected bytes")
