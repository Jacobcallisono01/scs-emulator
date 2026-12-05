"""Provisional SCS cartridge container and mapper rules."""
import struct
from pathlib import Path
MAGIC=b'SCS\x1a'
HEADER=struct.Struct('<4sBBBBIIII8s')
NAMES=['NONE','AXA23','AXEI44','AXAI62','MAXAI','MAXAI2']
K=1024
SIZES=(8,16,32,64)
def validate(mapper,prg,chr_,vram,flags=0):
    if mapper not in range(len(NAMES)) or vram not in SIZES or flags&~1: raise ValueError('invalid cartridge configuration')
    if not 4<=prg<=4*1024*K: raise ValueError('invalid program ROM size')
    if mapper==0:
        if prg+chr_>48*K: raise ValueError('mapperless cartridge exceeds 48 KiB total')
    elif mapper in (1,2):
        limit=(128 if mapper==1 else 256)*K
        if prg>limit or chr_>limit: raise ValueError('PRG or CHR exceeds mapper limit')
    elif prg+chr_> (1024,2048,4096)[mapper-3]*K: raise ValueError('combined ROM exceeds mapper limit')
def pack(prg,chr_=b'',mapper=0,vram=8,flags=0):
    import zlib
    validate(mapper,len(prg),len(chr_),vram,flags)
    data=prg+chr_
    return HEADER.pack(MAGIC,1,mapper,vram,flags,len(prg),len(chr_),zlib.crc32(data),0,b'\0'*8)+data
def unpack(data):
    import zlib
    if len(data)<HEADER.size: raise ValueError('truncated SCS header')
    magic,ver,mapper,vram,flags,p,c,crc,res,tail=HEADER.unpack_from(data)
    if magic!=MAGIC or ver!=1 or res or any(tail): raise ValueError('unsupported SCS header')
    validate(mapper,p,c,vram,flags)
    payload=data[HEADER.size:]
    if len(payload)!=p+c or zlib.crc32(payload)!=crc: raise ValueError('bad cartridge size or CRC')
    return mapper,vram,flags,payload[:p],payload[p:]
