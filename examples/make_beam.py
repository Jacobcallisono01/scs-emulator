#!/usr/bin/env python3
"""Native 65C02 cartridge: direct-color split every scanline, with WSYNC."""
from pathlib import Path
r=bytearray([0xea])*8192
# init color and enable direct output, sync; each scanline: white at start,
# delay 310-ish cycles, change color; wait through blanking, repeat.
# Restore white during HBLANK before WSYNC to keep the next line clean.
c=bytearray.fromhex('78 D8 A9 E0 8D CF 3F A9 01 8D D0 3F 8D CE 3F')
loop=len(c)
c+=bytes([0xea])*155 # 310 cycles
c+=bytes.fromhex('A9 9A 8D CF 3F') # change at 316
c+=bytes([0xea])*170 # phase 656, blanking
c+=bytes.fromhex('A9 E0 8D CF 3F 8D CE 3F')
c+=bytes([0x4c,(0xe000+loop)&255,(0xe000+loop)>>8])
r[:len(c)]=c;r[-6:]=bytes([0,0xe0])*3
Path(__file__).with_name('beam.rom').write_bytes(r)
