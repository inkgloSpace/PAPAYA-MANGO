"""PMP2 portable preset container. No access to device flash or USB."""
from __future__ import annotations

import argparse
import json
import pathlib
import re
import struct
import uuid
import zlib

from app_identity import parse_uuid

BLOCK = 512
HEADER = 80
DATA = 424
MAX_PAYLOAD = 16384
MAX_BLOCKS = 39
FORMAT = "<4sHH16sIIII IHHII24s"
assert struct.calcsize(FORMAT) == HEADER

def crc32(value):
    return zlib.crc32(value) & 0xffffffff

def label_bytes(name):
    if not isinstance(name,str) or not re.fullmatch(r"[A-Za-z0-9 _.\-]{0,23}",name):
        raise ValueError("Preset label must be 0–23 ASCII letters, digits, spaces, dots, underscores or hyphens")
    return name.encode("ascii").ljust(24,b"\0")

def header(app_uuid, hardware, slot, schema, length, payload_crc, index, count, label):
    for value,minimum in ((hardware,1),(slot,0),(schema,1)):
        if type(value) is not int or not minimum<=value<0xffffffff:
            raise ValueError("Invalid hardware revision, preset key or schema")
    if not 1<=length<=MAX_PAYLOAD or count!=(length+DATA-1)//DATA or not 0<=index<count:
        raise ValueError("Invalid preset size or block count")
    return struct.pack(FORMAT,b"PMP2",2,HEADER,parse_uuid(app_uuid).bytes,
                       hardware,slot,schema,length,payload_crc,index,count,0,0,label_bytes(label))

def encode(payload, *, app_uuid, slot, schema, hardware=1, label=""):
    payload=bytes(payload)
    if not 1<=len(payload)<=MAX_PAYLOAD:
        raise ValueError("Preset payload must be 1 through 16384 bytes")
    count=(len(payload)+DATA-1)//DATA
    check=crc32(payload)
    blocks=[]
    for i in range(count):
        block=header(app_uuid,hardware,slot,schema,len(payload),check,i,count,label)
        block+=payload[i*DATA:(i+1)*DATA].ljust(DATA,b"\0")+b"END2"
        blocks.append(block+struct.pack("<I",crc32(block)))
    return b"".join(blocks)

def decode(data, *, expected_uuid=None, expected_hardware=None):
    if not len(data)%BLOCK==0 or not 1<=len(data)//BLOCK<=MAX_BLOCKS:
        raise ValueError("Invalid PMP2 file length")
    chunks={}
    meta=None
    for offset in range(0,len(data),BLOCK):
        block=data[offset:offset+BLOCK]
        if block[504:508]!=b"END2" or crc32(block[:508])!=struct.unpack_from("<I",block,508)[0]:
            raise ValueError("Invalid PMP2 sector CRC or footer")
        magic,version,size,raw,hw,slot,schema,length,check,index,count,flags,reserved,name=struct.unpack_from(FORMAT,block)
        if (magic,version,size)!=(b"PMP2",2,HEADER) or flags or reserved:
            raise ValueError("Unsupported PMP2 header")
        identity=str(parse_uuid(uuid.UUID(bytes=raw)))
        label=name.split(b"\0",1)[0].decode("ascii")
        if header(identity,hw,slot,schema,length,check,index,count,label)!=block[:HEADER]:
            raise ValueError("Noncanonical PMP2 header")
        if count!=len(data)//BLOCK or index in chunks:
            raise ValueError("Missing or duplicate PMP2 sector")
        used=min(DATA,length-index*DATA)
        if any(block[HEADER+used:504]):
            raise ValueError("Invalid PMP2 padding")
        fields=dict(app_uuid=identity,hardware=hw,slot=slot,schema=schema,length=length,
                    payload_crc32=check,label=label)
        if meta is not None and fields!=meta:
            raise ValueError("Mixed PMP2 records")
        meta=fields
        chunks[index]=block[HEADER:HEADER+used]
    payload=b"".join(chunks[i] for i in range(len(chunks)))
    if len(payload)!=meta["length"] or crc32(payload)!=meta["payload_crc32"]:
        raise ValueError("Invalid PMP2 payload CRC")
    if expected_uuid is not None and str(parse_uuid(expected_uuid))!=meta["app_uuid"]:
        raise ValueError("Preset belongs to another application")
    if expected_hardware is not None and expected_hardware!=meta["hardware"]:
        raise ValueError("Preset hardware revision mismatch")
    return meta,payload

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    sub=parser.add_subparsers(dest="action",required=True)
    p=sub.add_parser("pack")
    p.add_argument("payload",type=pathlib.Path)
    p.add_argument("output",type=pathlib.Path)
    p.add_argument("--app-uuid",required=True)
    p.add_argument("--slot",type=int,required=True)
    p.add_argument("--schema",type=int,required=True)
    p.add_argument("--hardware-revision",type=int,default=1)
    p.add_argument("--label",default="")
    p=sub.add_parser("inspect")
    p.add_argument("input",type=pathlib.Path)
    p.add_argument("--app-uuid")
    p.add_argument("--hardware-revision",type=int)
    try:
        args=parser.parse_args()
        if args.action=="pack":
            with args.payload.open("rb") as f: payload=f.read(MAX_PAYLOAD+1)
            result=encode(payload,app_uuid=args.app_uuid,slot=args.slot,schema=args.schema,
                          hardware=args.hardware_revision,label=args.label)
            with args.output.open("xb") as f:f.write(result)
        else:
            with args.input.open("rb") as f: data=f.read(MAX_BLOCKS*BLOCK+1)
            meta,_=decode(data,expected_uuid=args.app_uuid,expected_hardware=args.hardware_revision)
            print(json.dumps(meta,indent=2))
    except (ValueError,OSError) as exc:
        parser.error(str(exc))
if __name__=="__main__":
    main()
