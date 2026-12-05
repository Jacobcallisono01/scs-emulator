#!/usr/bin/env python3
"""Build an 8 KiB raw SCS cartridge; no external assembler needed."""
from pathlib import Path
rom=bytearray([0xea])*8192
# Start at E000, set mode F, fill 256 pixels on each of the first 31 rows.
# Each bank 0 page is written with the color index in X; this proves CPU VRAM writes.
code=bytes.fromhex('78 D8 A9 0F 8D C0 3F A9 00 8D C1 3F 85 00 A9 20 85 01 A2 00 8A A0 00 91 00 C8 D0 FB E6 01 E8 E0 1F D0 F1 DB')
rom[:len(code)]=code
# Reset, NMI and IRQ vectors all point to E000.
rom[-6:]=bytes([0,0xe0])*3
Path(__file__).with_name('demo.rom').write_bytes(rom)
