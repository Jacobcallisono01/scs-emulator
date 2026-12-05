#!/usr/bin/env python3
"""Prototype SAS1 fixed-step 2-bit DPCM converter. Python 3 + ffmpeg (encode only)."""
import argparse
import array
import pathlib
import struct
import subprocess
import sys
import wave

HEADER = struct.Struct('<4sIIBBH')
DELTAS = (-3, -1, 1, 3)

def clamp(x):
    return min(255, max(0, x))

def encode(samples, step, initial=128):
    p = initial
    out = bytearray((len(samples)+3)//4)
    for i, target in enumerate(samples):
        choices = [clamp(p+d*step) for d in DELTAS]
        code = min(range(4), key=lambda c: (abs(target-choices[c]), abs(DELTAS[c])))
        p = choices[code]
        out[i//4] |= code << (6-2*(i%4))
    return bytes(out)

def decode(data, count, step, initial=128):
    if len(data) != (count+3)//4:
        raise ValueError('Incorrect DPCM payload length')
    p = initial
    out = bytearray(count)
    for i in range(count):
        code = (data[i//4] >> (6-2*(i%4))) & 3
        p = clamp(p+DELTAS[code]*step)
        out[i] = p
    return bytes(out)

def read_sas(path):
    data = pathlib.Path(path).read_bytes()
    if len(data)<HEADER.size:
        raise ValueError('Truncated SAS1 header')
    magic,rate,count,initial,step,reserved=HEADER.unpack_from(data)
    if magic!=b'SAS1' or not 1<=rate<=192000 or not 1<=step<=85 or reserved:
        raise ValueError('Unsupported or invalid SAS1 header')
    payload=data[HEADER.size:]
    if len(payload)!=(count+3)//4:
        raise ValueError('Incorrect payload length')
    return rate,count,initial,step,payload

def pcm_from_file(path, rate):
    b = subprocess.run(['ffmpeg','-nostdin','-v','error','-i',str(path),'-map','0:a:0','-vn','-ac','1','-ar',str(rate),'-f','u8','-acodec','pcm_u8','pipe:1'],check=True,stdout=subprocess.PIPE).stdout
    if not b:
        raise ValueError('Input contains no decoded audio samples')
    return b

def main():
    p=argparse.ArgumentParser(description=__doc__)
    subs=p.add_subparsers(dest='cmd',required=True)
    e=subs.add_parser('encode'); e.add_argument('input'); e.add_argument('output'); e.add_argument('--rate',type=int,default=8000); e.add_argument('--step',type=int,default=4); e.add_argument('--initial',type=int,default=128); e.add_argument('--raw',action='store_true',help='write packed codes only, without header')
    d=subs.add_parser('decode'); d.add_argument('input'); d.add_argument('output')
    i=subs.add_parser('info'); i.add_argument('input')
    a=p.parse_args()
    try:
        if a.cmd=='encode':
            if not 1<=a.rate<=192000 or not 1<=a.step<=85 or not 0<=a.initial<=255:
                raise ValueError('Rate must be 1–192000, step 1–85, initial 0–255')
            pcm=pcm_from_file(a.input,a.rate)
            if len(pcm)>0xffffffff: raise ValueError('Too many samples')
            payload=encode(pcm,a.step,a.initial)
            header=HEADER.pack(b'SAS1',a.rate,len(pcm),a.initial,a.step,0)
            pathlib.Path(a.output).write_bytes(payload if a.raw else header+payload)
            print(f'{len(pcm)} samples, {a.rate} Hz, step {a.step}, initial {a.initial}; {len(payload)} payload bytes, {len(pcm)/a.rate:.3f} seconds')
        else:
            rate,count,initial,step,payload=read_sas(a.input)
            print(f'{count} samples, {rate} Hz, step {step}, initial {initial}; {len(payload)} payload bytes, {count/rate:.3f} seconds')
            if a.cmd=='decode':
                with wave.open(a.output,'wb') as w:
                    w.setnchannels(1); w.setsampwidth(1); w.setframerate(rate); w.writeframes(decode(payload,count,step,initial))
    except (OSError,ValueError,subprocess.CalledProcessError) as exc:
        p.exit(1,f'Error: {exc}\n')

if __name__=='__main__': main()
