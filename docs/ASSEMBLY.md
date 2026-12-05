# Sakuriel Computer System
## 6502 / 65C02 Assembly Programming Manual
**Native emulator 0.7.0 · SDK cartridge format 1 · provisional hardware revision**

This manual describes the actual native emulator and included assembler, not SakuBASIC. All numbers prefixed `$` are hexadecimal; `%` indicates binary. KiB = 1024 bytes. The physical SCS has not yet been built. Register assignments, timing, MIM, mapper and SAS/Maxia details are software prototypes, not electrical specifications.

### 1. Build and run

On Debian 13 (or another Linux with X11/XWayland):

```sh
sudo apt install build-essential libx11-dev python3 libasound2t64 ffmpeg
make
make test
./scs examples/hello.scs
```

ALSA is optional at runtime; missing audio device/library does not prevent emulation. FFmpeg is used only by the audio converter. `SCS_NO_AUDIO=1 ./scs ...` disables host audio initialization. The emulator is C, while the SDK is Python 3.

Create `game.asm` in the emulator directory, then:

```sh
python3 scsbuild.py asm game.asm -o game.scs
./scs game.scs
python3 scsbuild.py info game.scs
```

Options for `asm` and `pack`: `--mapper NONE|AXA23|AXEI44|AXAI62|MAXAI|MAXAI2`, `--chr graphics.bin` (repeatable; files concatenate in the supplied order), `--vram 8|16|32|64`, `--maxia`; `asm` also accepts `--rom-size 2|4|8|16|32|48` (KiB). Default minimum VRAM is 8 KiB. Declare the real requirement: the loader rejects cartridges that need more than the configured VRAM. `pack` wraps an externally assembled PRG binary, not source text. `info` checks the header and checksum.

### 2. CPU and memory model

The target is W65C02S-style 8-bit assembly, nominally 14 MHz. Use ordinary 6502 instructions or CMOS extensions. A, X and Y are 8-bit registers, SP is an 8-bit stack pointer, PC is 16 bits. Status bits (7 to 0): N V U B D I Z C. N is sign, V signed overflow, U reserved/one, B is the pushed break marker, D decimal mode, I interrupt disable, Z zero, C carry/no borrow. Reset starts at the little-endian vector at `$FFFC`, with interrupts disabled and stack pointer `$FD` in this emulator. Establish your own stack and clear decimal mode. The stack grows down within `$0100–$01FF`; zero page `$0000–$00FF` is useful for pointers. Work RAM is cleared on loading cartridges. There is no firmware call ABI for cartridge applications.

| CPU address | Function |
|---|---|
| `$0000–$00FF` | Zero page work RAM |
| `$0100–$01FF` | Stack page |
| `$0200–$1FFF` | General work RAM |
| `$2000–$3FFF` | 8 KiB video window |
| `$3FC0–$3FFF` | I/O overlay when enabled |
| `$4000–$FFFF` | Mapperless ROM, right aligned, or mapped program ROM |
| `$4000` write | Overlay enable bit 0; reads still return ROM |
| `$FFFA–$FFFB` | NMI vector |
| `$FFFC–$FFFD` | RESET vector |
| `$FFFE–$FFFF` | IRQ/BRK vector |

Physical VRAM is selectable: 8, 16, 32 or 64 KiB. `VRBANK` selects one 8 KiB page. Out-of-range bank values wrap modulo installed banks. Access the last 64 bytes of any bank by temporarily disabling overlay: `STZ $4000`, then do the writes, then `LDA #1 / STA $4000`. Disable IRQ during this sequence if an IRQ handler uses I/O; also ensure vblank NMI is disabled or its handler knows the overlay state. Do not assume registers can be accessed while overlay is disabled. Physical address = bank × 8192 + (CPU address − `$2000`). Example: VRAM `$A123` is bank 5, CPU `$2123`.

### 3. First 2 KiB application

Save as `game.asm` at the project root. `scs.inc` is the authoritative symbol include.

```asm
.include "scs.inc"
.org $F800
reset:
    SEI
    CLD
    LDX #$FF
    TXS
    LDA #1
    STA SCREEN
    LDA #'H'
    STA $2000
    LDA #$E0
    STA $2001
    STZ $2002
    LDA #2
    STA $2003
    STP
irq:
    RTI
.org $FFFA
.word irq,reset,irq
```

`python3 scsbuild.py asm game.asm --rom-size 2 -o game.scs`. This produces 2048 bytes PRG plus the 32-byte cartridge header. Mode 1 displays an underlined H. `STP` halts CPU execution until reset; video and SAS clocks continue. Use `BRA loop` for a running program. To return from an interrupt use RTI, not RTS. An actual SakuBASIC ROM is not installed in 0.4; the no-cartridge screen is a preview.

### 4. Assembly language and SDK syntax

Comments start with `;`. Labels end with `:`. Symbols are case-insensitive. Equates must reference previously known symbols. Labels can be forward-referenced in instructions and data. The assembler chooses a zero-page mode only if the address is known to be small or no absolute encoding exists; use `!address` to force an absolute operand. Forward references may therefore assemble to an absolute instruction. There is no automatic relocation or multibank linker. Relative branches must be within −128..127 bytes of the next instruction; use an inverse conditional branch around `JMP` for longer distances.

| Syntax | Meaning | Example |
|---|---|---|
| `#value` | Immediate | `LDA #$20` |
| `address` | Zero page or absolute | `LDA $10`, `LDA $2000` |
| `address,X` | Indexed X | `STA $2000,X` |
| `address,Y` | Indexed Y | `LDA $C100,Y` |
| `(zp,X)` | Indexed indirect | `LDA ($20,X)` |
| `(zp),Y` | Indirect indexed | `STA ($20),Y` |
| `(zp)` | CMOS zero-page indirect | `LDA ($20)` |
| `(address)` | Indirect jump | `JMP ($0200)` |
| `(address,X)` | CMOS indexed indirect jump | `JMP ($C000,X)` |
| `A` | Accumulator | `ASL A` |
| `label` | Relative branch | `BNE loop` |
| `zp,label` | Bit branch | `BBR0 $20,loop` |

Directives: `.org address` sets output location; `.byte` emits bytes; `.word` emits little-endian words; `.text "string"` encodes CP437 (your modified font may draw other symbols); `.fill count,value` repeats a byte; `.incbin "file"` embeds a binary; `.include "file"` inserts assembly. Paths are relative to the source file containing the directive. Expressions support decimal, `$hex`, `%binary`, character literals, `+ - * // % << >> & | ^ ~`, parentheses, and `<symbol` / `>symbol` for low/high byte. `.org` and `.fill` count need known values. The reset vector is mandatory. Output must be in `$4000–$FFFF` and not overlap; gaps are FF. Examples in `examples/` use `../scs.inc`.

Instruction groups: load/store (`LDA LDX LDY STA STX STY STZ`); transfers (`TAX TAY TXA TYA TSX TXS`); math (`ADC SBC INC DEC INX INY DEX DEY`); compare (`CMP CPX CPY`); logic (`AND ORA EOR BIT TSB TRB`); shifts (`ASL LSR ROL ROR`); stack (`PHA PLA PHP PLP PHX PLX PHY PLY`); branches (`BCC BCS BEQ BNE BMI BPL BVC BVS BRA BBR0–7 BBS0–7`); bit changes (`RMB0–7 SMB0–7`); flow (`JMP JSR RTS RTI BRK NOP WAI STP`); flags (`CLC SEC CLI SEI CLD SED CLV`). `ADC` uses carry in; `SBC` subtracts the complement of carry in, so use SEC for ordinary subtraction. `CMP` sets carry when A >= operand (unsigned). `BIT #imm` only updates Z. N/Z reflect the result of most loads and ALU operations. Check the W65C02 reference for full opcode timing: the emulator is instruction-level, not a certified cycle-accurate CPU.

16-bit addition example (little endian):

```asm
CLC
LDA $10
ADC $12
STA $10
LDA $11
ADC $13
STA $11
```

### 5. Cartridge ROM and banking

Raw `.rom` images are mapperless and use legacy video conventions (§8). Prefer `.scs` for new programs. Mapperless PRG is right-aligned at `$FFFF`; unused lower ROM reads `$FF`, not mirrors. ROM writes are ignored except overlay control at `$4000`.

| PRG KiB | Start | Packaged bytes without CHR |
|---:|---|---:|
| 2 | `$F800` | 2080 |
| 4 | `$F000` | 4128 |
| 8 | `$E000` | 8224 |
| 16 | `$C000` | 16416 |
| 32 | `$8000` | 32800 |
| 48 | `$4000` | 49184 |

Format 1 header, 32 bytes, little endian:

| Offset | Length | Meaning |
|---:|---:|---|
| 0 | 4 | `53 43 53 1A` magic |
| 4 | 1 | Version 1 |
| 5 | 1 | Mapper ID |
| 6 | 1 | Minimum VRAM in KiB: 8/16/32/64 |
| 7 | 1 | Flags: bit 0 Maxia present; other bits zero |
| 8 | 4 | PRG byte length |
| 12 | 4 | CHR byte length |
| 16 | 4 | CRC32 of PRG+CHR (standard zlib CRC32) |
| 20 | 12 | Reserved, zero |
| 32 | variable | PRG followed by CHR |

| ID | Mapper | Capacity |
|---|---|---|
| 0 | NONE | 48 KiB combined PRG+CHR |
| 1 | AXA23 | 128 KiB PRG and 128 KiB CHR |
| 2 | AXEI44 | 256 KiB PRG and 256 KiB CHR |
| 3 | AXAI62 | 1 MiB combined |
| 4 | MAXAI | 2 MiB combined |
| 5 | MAXAI2 | 4 MiB combined |

All five mapped types currently share the same provisional banking scheme: `$4000–$7FFF` selected by PRG_BANK0, `$8000–$BFFF` by PRG_BANK1, `$C000–$FFFF` fixed final bank. Bank register modulo padded PRG bank count; starts at bank 0 and 1. PRG is left-padded FF to a multiple of 16 KiB. Up to 256 banks. The fixed bank should contain vectors, interrupt handlers and routines switching other banks. Never switch out the bank from which you are executing unless you deliberately transfer control. Store graphics and samples in CHR or PRG. CHR is not automatically copied to VRAM. CHR_LO/MID/HI set a 24-bit byte pointer; reads of CHR_DATA increment it, and return FF beyond the end. Writes to CHR_DATA are ignored. Repeating `--chr` concatenates multiple character-ROM files into one ordered CHR image; no per-file relocation is performed. Use 16 KiB-aligned input files if each file should begin at a fresh CHR bank boundary. The SDK assembler produces a flat image at most 48 KiB, so for larger cartridges assemble banks separately using an external tool/linker or combine independently produced binaries, then `pack`. No automatic cross-bank relocation.

```asm
LDA #2
STA PRG_BANK0
LDA $4000     ; first byte in PRG bank 2 (read)
STZ CHR_LO
STZ CHR_MID
STZ CHR_HI
LDX #0
copy:
    LDA CHR_DATA
    STA $2000,X
    INX
    BNE copy
```

### 6. Complete register reference

These names are in `scs.inc` (or are individual offsets of listed base symbols). R=read, W=write. Unspecified/reserved bits should be zero. All I/O except `$4000` requires overlay on.

| Address | R/W | Name / behavior |
|---|---|---|
| `$3FC0` | RW | SCREEN, eight-bit mode ID; valid change clears active storage and scroll, cancels Maxia job |
| `$3FC1` | RW | VRBANK, bank modulo available banks |
| `$3FC2` | RW | SCROLLX, sprite background X |
| `$3FC3` | RW | SCROLLY, sprite background Y |
| `$3FC4` | R | KEY, FIFO pop; zero if empty |
| `$3FC5` | R | KEY_READY, 1 if data available |
| `$3FC6–C7` | R | PAD1/PAD2, bits 0–7 = Up, Down, Left, Right, A, B, Start, Select |
| `$3FC8–C9` | R | MOUSE_X/Y, 0–255 / 0–199 |
| `$3FCA` | R | MOUSE_BUTTONS, left/middle/right bits 0/1/2 |
| `$3FDE` | R | PAD1_HEART, bit 0 active while the player-one heart button is pressed |
| `$3FCB` | R | BEAM_X, 255 in horizontal blank |
| `$3FCC` | R | BEAM_Y, low byte |
| `$3FCD` | R | VIDEO_STATUS: 0 Y high, 1 HBLANK, 2 VBLANK, 6 rejected mode, 7 IRQ pending |
| `$3FCE` | W | WSYNC, wait to next scanline boundary |
| `$3FCF` | RW | BEAM_COLOR, master palette index |
| `$3FD0` | RW | BEAM_CONTROL, bit 0 direct beam enable |
| `$3FD1–D2` | RW | RASTER_Y_LO/HI, compare line low byte and high bit 0 |
| `$3FD3` | RW | RASTER_CONTROL: bit 0 raster IRQ, bit 1 vblank NMI |
| `$3FD4` | W | IRQ_ACK, clear IRQ |
| `$3FD5` | R/W | Read VRAM_SIZE in KiB; writes select CHR_TILE_BANK, a 16 KiB CHR page shared by BG and sprites |
| `$3FD6–D7` | RW | CHR_LO/MID |
| `$3FD8` | R | CHR_DATA, auto-increment |
| `$3FD9–DA` | RW | PRG_BANK0/1 |
| `$3FDB` | R | TAPE_STATUS: 0 mounted, 1 readable, 2 recording allowed |
| `$3FDC` | RW | TAPE_DATA, byte transfer and auto-advance |
| `$3FDD` | W | TAPE_CONTROL, bit 0 rewind |
| `$3FDE` | R | PAD1_HEART, bit 0 active while the player-one heart button is pressed |
| `$3FDF` | RW | CHR_HI |
| `$3FE0` | RW | MAXIA_STATUS/COMMAND, read bit 0 present and 7 busy; write 1 depth clear or 2 triangle |
| `$3FE1–E3` | RW | MAXIA_VERTEX0, X/Y/Z |
| `$3FE4–E6` | RW | MAXIA_VERTEX1, X/Y/Z |
| `$3FE7–E9` | RW | MAXIA_VERTEX2, X/Y/Z |
| `$3FEA` | RW | MAXIA_COLOR, indexed color |
| `$3FEB` | RW | SAS_INDEX, indexed sound register selector |
| `$3FEC` | RW | SAS_DATA, read/write selected register |
| `$3FED` | R | SAS_FREE, free DPCM FIFO byte slots 0–64 |
| `$3FEE` | RW | SPS_LINK_DATA, read/pop RX byte or write/send TX byte |
| `$3FEF` | RW | SPS_LINK_STATUS: bit 0 RX ready, bit 1 configured, bit 2 overflow/send failure; write bit 2 to clear error |
| `$3FF0–FF` | RW | BITMAP_PALETTE, 16 master indices for indexed bitmap modes |

### 7. SVS modes and video memory

All modes display on a 256×200 host canvas. Low-resolution modes repeat pixels horizontally and/or vertically. Rejected mode changes preserve the old mode and set status bit 6; a successful change clears it. Always check VRAM before requesting a large mode. Mode selection is eight bits; `$14–$FF` currently invalid.

| Mode | Type / logical resolution | Colors | Physical bytes | Minimum VRAM KiB |
|---|---|---:|---:|---:|
| 00 | 32×25 text, 8×8 | 256 | 3200 | 8 |
| 01 | 40×25 text, 6×8 | 256 | 4000 | 8 |
| 02 | 256×200 sprites, 1bpp | up to 17 | 8192 | 8 |
| 03 | 256×200 sprites, 2bpp | up to 49 | 8192 | 8 |
| 04 | 128×100, 1bpp | 2 | 1600 | 8 |
| 05 | 128×100, 2bpp | 4 | 3200 | 8 |
| 06 | 128×100, 4bpp | 16 | 6400 | 8 |
| 07 | 128×100, 8bpp | 256 | 12800 | 16 |
| 08 | 128×200, 1bpp | 2 | 3200 | 8 |
| 09 | 128×200, 2bpp | 4 | 6400 | 8 |
| 0A | 128×200, 4bpp | 16 | 12800 | 16 |
| 0B | 128×200, 8bpp | 256 | 25600 | 32 |
| 0C | 256×200, 1bpp | 2 | 6400 | 8 |
| 0D | 256×200, 2bpp | 4 | 12800 | 16 |
| 0E | 256×200, 4bpp | 16 | 25600 | 32 |
| 0F | 256×200, 8bpp | 256 | 51200 | 64 |
| 10 | 256×200 MIM | 65536 codes | 64000 | 64 |
| 11 | 256×100 MIM | 65536 codes | 32000 | 32 |
| 12 | 128×200 MIM | 65536 codes | 32000 | 32 |
| 13 | 128×100 MIM | 65536 codes | 16000 | 16 |

A screen cannot contain more unique visible pixel colors than its pixel count. MIM's 16-bit state is a color space, not an unconditional 65536 different colors on a single frame. Host B/W and saturation settings cannot be overridden by software. `SCS-master-palette.rgb` is 256 RGB triples (768 bytes); native master code `LLLCCCCC` consists of 3 luma bits and 5 chroma bits, with chroma 0 gray, 1–15 inner wheel, 16–31 outer wheel. Defaults .42/.82. RGB saturation adjustment is an approximation that preserves the supplied palette at factory settings, not a calibrated NTSC encoder.

### 8. Text mode programming

Each new `.scs` text cell is 4 bytes: character code, foreground master index, background master index, attributes. Attributes bit 0 blink (off for alternating 30-frame intervals), bit 1 underline (last glyph row); other bits reserved. Foreground/background independent 8 bits each. Mode 0 has 32 columns, mode 1 40, both 25 rows. Mode 1 has eight pixels of border at each side. Cell physical offset = 4 × (row × columns + column). For row 3, col 5 in Mode 1, offset `$01F4`, CPU `$21F4` in bank 0. Original `scs1.bin` is 256 glyphs × 8 bytes; `scs1-narrow.bin` uses 6 high bits per row, derived narrow font. The font is built in, not writable via VRAM.

Raw legacy `.rom` uses 3-byte cells without attributes and, at 64 KiB VRAM, physical `$FF00–$FF0F` for bitmap palette. At lower VRAM it uses registers. Do not mix those layouts with `.scs` software.

### 9. Sprite and tile modes

Both modes use 32×32 background tile storage (visible 32×25 without scrolling), 8×8 tiles, 400 sprite slots, first 16 enabled sprites per scanline. Background wraps in both directions modulo 256 pixels. Background and sprites use one shared 10-bit logical character set. Tile IDs `$000–$0FF` use writable pattern RAM; `$100–$3FF` are fetched directly from the selected CHR ROM bank. Each selected bank is 16 KiB; it supplies 768 extra Mode 3 tiles (12 KiB) or 768 extra Mode 2 tiles (6 KiB). `CHR_TILE_BANK` selects the page; reads from `$3FD5` still return installed VRAM size. Switching the bank changes the mapped character patterns but does not copy bytes or consume emulated CPU time. A register write during a scanline affects subsequent scanlines, since normal graphics are sampled at each scanline start. VRAM physical layout in bank 0:

| Range | Meaning |
|---|---|
| `$0000–$0FFF` | Pattern RAM: 256 × 8 bytes in Mode 2 or 256 × 16 in Mode 3; used for logical tile IDs `$000–$0FF` |
| `$1000–$17FF` | 1024 background entries: tile low byte, attribute byte; attribute bits 0–2 select palette and bits 3–4 are tile ID bits 8–9 |
| `$1800–$1E3F` | 400 sprite entries: X, Y, tile, attribute |
| `$1E40` | Shared background color |
| `$1E41–$1E58` | Eight background palettes × 3 nonzero colors |
| `$1E59–$1E70` | Eight sprite palettes × 3 nonzero colors |
| `$1E80–$1EE3` | 400 sprite tile-ID extensions, packed 2 bits per sprite (4 sprites per byte) |

Tile pattern row: bit 7 is leftmost; Mode 2 one byte per row. Mode 3 two interleaved plane bytes per row, low plane then high; pixel = low bit + 2×high bit. Mode 2 only uses first nonzero color of each palette. Background pixel 0 uses shared backdrop. Sprite pixel 0 transparent. Background tile ID = map tile byte + attribute bits 3–4 shifted into bits 8–9; background palette remains attribute bits 0–2. Sprite tile ID = sprite tile byte + its 2-bit value from the `$1E80–$1EE3` extension table; the existing sprite attribute byte remains unchanged (`PPPVHBE`: bits 7–5 palette, 4 vertical flip, 3 horizontal flip, 2 behind nonzero background, 1 reserved, 0 enable). Lower index wins overlapping nontransparent sprite pixels even if hidden by solid BG. X/Y are unsigned screen coordinates, right/bottom clip, no wrapping sprites. A full 400-sprite display requires arranging them so at most 16 intersect each scanline.

Example (after choosing Mode 3, VRAM bank 0, and CHR tile bank 0):

```asm
LDA #3
STA SCREEN
LDA #$FF
STA $2000      ; tile 0, row 0 low plane
STZ $2001      ; high plane
LDA #$E0
STA $3E41      ; BG palette 0 color 1
LDA #$9A
STA $3E59      ; sprite palette 0 color 1
LDA #32
STA $3800      ; sprite 0 X
STA $3801      ; Y
STZ $3802      ; tile 0
LDA #1
STA $3803      ; enable
```

#### Extended tile IDs and character ROM banking

```asm
; Select the second 16 KiB CHR page for shared background/sprite tiles
LDA #1
STA CHR_TILE_BANK

; Background map entry 0: tile ID $12C (300), background palette 0
LDA #$2C
STA $3000      ; map tile low byte (VRAM bank 0)
LDA #$08
STA $3001      ; upper tile bits = 1 in bits 3-4; palette = 0

; Sprite 0: tile ID $2BC (700), upper bits packed into $1E80
LDA #2
STA $3E80      ; sprite 0 high tile bits, bits 1-0
```

Sprite extension byte `$1E80 + (sprite_index / 4)` stores four 2-bit high fields, least-significant field first. For example, sprite 0 occupies bits 1–0 and sprite 1 occupies bits 3–2. Tile IDs 0–255 continue to use the original VRAM pattern RAM, so existing 8-bit tile assets remain valid. The concatenated CHR image is divided into consecutive 16 KiB pages; the final partial page reads as blank where the requested byte is outside CHR ROM. Repeated `--chr` inputs are concatenated byte-for-byte without automatic padding, so pad an earlier file to a 16 KiB boundary when the next file must begin at a new bank.

### 10. Conventional bitmap modes

Framebuffer starts at physical VRAM 0. Pixels are packed row-major, MSB first. Let B be bits/pixel and W logical width. Byte offset = floor((y×W+x)×B/8), shift = 8−B−((y×W+x)×B mod 8). For partial bytes, preserve other pixels with a mask. 8bpp uses master color directly; other modes use first 2/4/16 entries of BITMAP_PALETTE. The palette is separate from framebuffer, including in the 8 KiB model. On mode set low-depth palette defaults to evenly spaced master luma codes (last = `$E0`).

Mode 6: 128×100, 64 bytes/row. `$12` writes two pixels, indices 1 and 2. To fill first four rows, write 256 bytes at `$2000–$20FF` in bank 0; see `examples/bitmap.asm`. Mode 9: 128×200, 32 bytes/row. Mode C: 256×200, 32 bytes/row. All three need 6400 bytes. Mode F: 256×200, 256 bytes/row, bank changes every 32 rows; temporarily turn overlay off for the last 64 bytes of a bank. For 8bpp, writing `$E0` produces white at factory palette. Work with logical coordinates, not scaled host window coordinates.

### 11. MIM (Mix and Modify)

Modes `$10–$13` use a provisional 10-bit pixel instruction: top 2 bits operation, bottom 8 bits data. Four pixels occupy 5 bytes, MSB first. State resets to luma 0, phase 0, saturation 0 at start of every logical line. Operation 0 displays the direct master RGB color and initializes state from master code; operation 1 replaces 6-bit luma; 2 replaces 5-bit phase; 3 replaces 5-bit saturation. Modified colors are generated by an idealized polar YIQ-like conversion and currently use outer gain. Direct loads quantize master state to an approximation. B/W removes chroma. Saturation zero makes phase irrelevant. Adjacent pixels may need multiple operations to reach a desired color. There is no arbitrary random access to the final RGB of a modified pixel without the preceding state.

For codes `a,b,c,d` (0–1023), write: `a>>2`, `((a&3)<<6)|(b>>4)`, `((b&15)<<4)|(c>>6)`, `((c&63)<<2)|(d>>8)`, `d&255`. Example: direct `$E0`, luma 40, phase 8, saturation 16 -> codes `$0E0,$128,$208,$310`, bytes `$38,$12,$88,$23,$10`. The 256-wide line is 320 bytes; 128-wide line 160 bytes. A 64 KiB system fits full 64000-byte MIM mode. Maxia does not draw MIM yet. The encoding is provisional pending actual hardware design.

### 12. Input and game loop

Keyboard FIFO holds 31 pending bytes (32 slots, one reserved); new bytes are dropped if full. Poll KEY_READY then read KEY. X11 supplies the first byte from the keypress translation; not a full raw scancode or Unicode API. Controller bits are active-high: 0 up, 1 down, 2 left, 3 right, 4 A, 5 B, 6 START, 7 SELECT. The player-one heart-shaped action button is separate: read `PAD1_HEART` (`$3FDE`), bit 0. It is read-only. Host keyboard player 1 uses arrows/Z/X/Return/right Shift, with C for heart; player 2 uses WASD/F/G/T/R. Physical controllers use SDL2 GameController logical A/B/X/Back/Start/D-pad mappings when the SDL2 runtime recognizes the device. Logical X drives `$3FDE` for player 1 only. Up to two devices are hot-plugged; the left stick is also a digital D-pad. Unmapped SDL joysticks use a conventional raw button/hat/axis fallback, and `/dev/input/js*` remains a legacy fallback. Run `./scs --list-gamepads` to inspect devices; set `SCS_GAMEPAD_BACKEND=linux-js` to force the legacy backend. Supply a controller-specific SDL mapping with `SDL_GAMECONTROLLERCONFIG` or `SDL_GAMECONTROLLERCONFIG_FILE` when SDL does not map a device correctly. The physical labels and raw indexes vary by controller model, so the generic raw fallback is not universal. Host settings suppress game input. Mouse X/Y refer to 256×200 output, clamped; mouse buttons left/middle/right in bits 0/1/2. Lower-resolution games divide coordinates by their scale.

```asm
poll:
    LDA KEY_READY
    BEQ checkpad
    LDA KEY
    STA $2000
checkpad:
    LDA PAD1
    AND #%00001000
    BEQ poll
    INC $10
    BRA poll
```

Use edge detection for button actions: new presses = current AND NOT previous; maintain previous in work RAM. Update game logic once per frame rather than every poll. F1/F2/F3 host preview keys stop cartridge; F4 reload; F5 pause; F6 instruction step; F7 frame step; F8 host settings; F9 quick-save; F10 quick-load. Host reserved keys do not enter FIFO.

### 13. Raster timing, IRQ, NMI and beam racing

Provisional timing at 14 MHz: 890 clocks per line, 640 active clocks, 262 lines/frame, visible 0–199, 233180 clocks/frame (~60.04 Hz). Vblank lines 200–261. The emulator samples ordinary VRAM once at start of each line; writes midline may only affect later lines. Direct beam enable/color latch at instruction completion. A `STA absolute` takes four clocks; loading an immediate then writing takes six, not five. WSYNC finishes the instruction and advances to the next line boundary if not already there. This is not real NTSC analog timing. No DMA contention model or beam sprite overlay.

Poll vblank transition:

```asm
wait_active:
    LDA VIDEO_STATUS
    AND #4
    BNE wait_active
wait_blank:
    LDA VIDEO_STATUS
    AND #4
    BEQ wait_blank
```

For IRQ set target Y, enable bit 0 and CLI; IRQ stays asserted until IRQ_ACK or disabling raster IRQ. For NMI set bit 1 (one event at line 200). Save registers your handler modifies and restore them before RTI; keep stack balanced. Example handler:

```asm
irq:
    PHA
    STZ IRQ_ACK
    INC $20
    PLA
    RTI
```

To use beam racing, set BEAM_CONTROL=1, write BEAM_COLOR during scanline and use WSYNC. `examples/beam.rom` shows the raster transition; its generator `examples/make_beam.py` produces raw bytes. Avoid expecting bus-cycle accuracy or arbitrary 128 independent colors per line.

### 14. Raw cassette I/O

`.cas` is exactly a sequence of bytes; no header, WAV, pulse encoding or mandatory filesystem. Host cap 4 MiB. F8 loads a tape protected, creates a blank recordable tape, toggles record permission, rewinds, saves or ejects. Unsaved writes are marked dirty; saving clears the marker. Loading another tape is blocked while dirty; eject twice to discard. Software controls only byte I/O and rewind; it cannot mount a host file or enable recording. Transfers are instantaneous at instruction level, not real tape timing.

```asm
LDA TAPE_STATUS
AND #4
BEQ protected
LDA #$53
STA TAPE_DATA
LDA #1
STA TAPE_CONTROL
LDA TAPE_STATUS
AND #2
BEQ protected
LDA TAPE_DATA
STA $10
protected:
```

Reading when no readable byte returns 0 (so check status, since zero is valid data). Writing overwrites current position or appends, advances position, and never writes past cap. Rewind does not truncate. For your own save format consider signature, version, payload length and checksum; these are your application bytes, not a required tape header. See `examples/tape.asm`.

### 15. SAS sound programming (new in 0.4)

SAS has three pulse channels, triangle, white-noise (15-bit LFSR clocked noise approximation), and 2-bit DPCM. The mixer produces signed 16-bit mono samples at 48000 Hz, advances with emulated 14 MHz CPU clocks, and continues even after STP. It is not a finalized analog chip design; no envelopes, sweep, interrupts or automatic sample DMA yet. Each channel's phase is independent. For pulse/triangle, frequency is integer Hz; noise frequency is LFSR shift rate. Frequency is clamped to 24000 Hz; zero is silent. Host ALSA is optional. Settings mute doesn't alter guest registers.

SAS_INDEX selects a register, SAS_DATA reads/writes it. Index is not auto-incremented. Channel base = 4 × channel (0 pulse 1, 1 pulse 2, 2 pulse 3, 3 triangle, 4 noise). Each has:

| Offset | Register |
|---:|---|
| +0 | Frequency low byte |
| +1 | Frequency high byte |
| +2 | Volume low nibble (0–15) |
| +3 | Bit 0 enable; pulse duty bits 2–1: 00=12.5%, 01=25%, 10=50%, 11=75%; ignored for triangle/noise |

Play 440 Hz on pulse 1 at 50% duty:

```asm
LDX #0
STX SAS_INDEX
LDA #<440
STA SAS_DATA
INX
STX SAS_INDEX
LDA #>440
STA SAS_DATA
INX
STX SAS_INDEX
LDA #10
STA SAS_DATA
INX
STX SAS_INDEX
LDA #5
STA SAS_DATA
```

Disable by writing 0 to channel control. For melody changes update frequency registers; software implements envelopes by changing volume at frame/IRQ intervals.

DPCM indexed registers:

| Index (decimal) | Behavior |
|---:|---|
| 20/21 | Sample rate Hz low/high; clamp to 48000 |
| 22 | Step (0–85; larger values clamp; default 4) |
| 23 | Initial accumulator 0–255 (default 128) |
| 24 | Volume low nibble |
| 25 | bit 0 enable; write bit 1 to clear FIFO, underrun, phase and reload accumulator from initial; bit 1 self-clears |
| 26 | Write packed byte to FIFO (64 slots), silently dropped if full |
| 27 | Read bit 0 sticky underrun, bit 1 enabled; any write clears underrun |

SAS_FREE (`$3FED`) reads number of free byte slots. Each byte is four codes, MSB first: 00 subtract 3×step, 01 subtract step, 10 add step, 11 add 3×step; clip accumulator 0–255. On underrun the accumulator holds and sticky flag sets. FIFO byte is released after fourth code. Reset FIFO before feeding. Exact playback length requires software control (raw final byte may include up to 3 padding codes). To stream, check SAS_FREE before writes; at 8000 samples/s supply 2000 bytes/s. You can feed from PRG or CHR. Volume is independent of the other five channels.

Convert audio and embed it:

```sh
python3 sas_audio.py encode voice.wav voice.sas --rate 8000 --step 4
python3 sas_audio.py decode voice.sas preview.wav
python3 sas_audio.py encode voice.wav voice.bin --rate 8000 --step 4 --raw
```

Use `.incbin "voice.bin"` in cartridge source or `--chr voice.bin`; do not send the SAS1 header to FIFO. SAS1 file header: magic SAS1, 32-bit little-endian sample rate and count, initial byte, step byte, two zero bytes, packed payload. Converter supports rates higher than the present emulator; select ≤48000 Hz for exact playback. See `examples/sas.asm` for an executable all-six-channel example. Use `./scs --wav examples/sas.scs 60 output.wav` to export the actual emulated audio without a display or sound device (separate from raw cassette format). Frame count 1–36000. Example produces approximately one second at 48000 Hz.

### 16. Maxia coprocessor

Optional cartridge flag `--maxia` makes Maxia present. SVS retains scanout and color mode; Maxia writes pixel indices to conventional bitmap VRAM (4–F). Read status bit 0 presence, bit 7 busy. Commands latch arguments when accepted, writes while busy ignored. 1 clears private depth buffer to 255 in 256 CPU clocks; 2 draws flat triangle in 2048 clocks. Vertex coordinates X/Y/Z unsigned bytes, screen-space, smaller Z nearer. Depth comparison accepts equal depths. Color is masked to current bpp; at 8bpp master index, otherwise palette index. Triangle clips against logical screen dimensions. Mode change cancels pending command and clears depth. No transformations, texture mapping, line/blit commands or DMA contention yet. CPU can continue while command pending; completion writes the triangle in one batch, not continuous rasterization. Use the existing example `examples/maxia.asm`:

```sh
python3 scsbuild.py asm examples/maxia.asm --maxia -o triangle.scs
./scs triangle.scs
```

Check presence and wait for idle before writing arguments; issue command then wait before touching the same pixel memory or assuming output ready. `LDA MAXIA_STATUS / BMI wait` checks busy. Coordinates must be projected by CPU beforehand. For 3D use fixed-point transformations in RAM; this is not a full 3D GPU yet.

### 17. Debugging, compatibility and testing

Start with 8 KiB VRAM, smallest ROM, and simple mode 1 text to verify reset vector. Use `make test` for native regression suite; `tests/gui_smoke.py` needs Python Xlib and an isolated Xvfb display. F5 pause, F6 step, F7 frame, F4 reset cartridge. The title shows PC and mode. If black screen: verify vectors, `.org`, `--rom-size`, min VRAM, valid mode, overlay and bank selection; check master foreground versus background; remember mode change clears screen. If sprites invisible check enable, nonzero pattern bits, palette, clipping and 16 per-line cap. If tape not writing check mounted/record flags and position. If sound absent check SAS enables, nonzero volume/frequency, FIFO, host mute and ALSA device; export WAV to separate guest behavior from host sound problems.

Settings saved at `$XDG_CONFIG_HOME/scs-emulator.conf` or `~/.config/scs-emulator.conf` on closing settings or clean exit. Persisted: VRAM, B/W, wheel gains, pause-while-settings and host audio. Cartridge paths and tapes not automatically mounted on startup. If a cartridge fails due to saved VRAM, launch without cartridge and select higher VRAM. File paths are still entered manually in the GUI. Host rendering, timing and hardware interfaces are prototypes.

**Host save states (0.7.1):** F9 writes a quick state beside the loaded cartridge as `<cartridge>.state`; without a loaded cartridge it writes `scs-quick.state` in the current directory. F10 restores that file. The state contains CPU registers and execution status, RAM, VRAM, loaded PRG/CHR, tape contents and position, SAS state, Maxia depth/job state, raster timing, and display buffers. A CRC-32 detects damaged files and replacement is atomic. The format records C structure size and offsets, so use it with the same emulator build/ABI; cross-version and cross-architecture portability is not guaranteed.

### 18. Example cartridge index

| Source / cartridge | Demonstrates |
|---|---|
| `hello.asm` / `hello.scs` | Mode 1 text and attributes |
| `tiny.asm` / `tiny2.scs` | 2 KiB mapperless boot |
| `tiny4.asm` / `tiny4.scs` | 4 KiB boot |
| `tiny8.asm` / `tiny8.scs` | 8 KiB boot |
| `bitmap.asm` / `bitmap.scs` | Packed Mode 6 graphics |
| `input.asm` / `input.scs` | Controller/keyboard/mouse |
| `tape.asm` / `tape.scs` | Raw cassette I/O |
| `sas.asm` / `sas.scs` | All six SAS channels and FIFO |
| `maxia.asm` / `maxia.scs` | Depth-tested triangle |
| `beam.rom` | Raster/beam writes |
| `mapper-test.scs` | Mapper and CHR test fixture |

For further CPU study, use the W65C02S instruction documentation alongside this SCS-specific manual; the actual emulator source `cpu.c`, `video.c`, `raster.c`, `sas.c`, `cart.c` and `scs.inc` defines the current behavior when hardware specifications evolve.

### SPS Rev. E link programming (0.5)

See [LINK_PROTOCOL.md](../LINK_PROTOCOL.md) for transport setup, port reservation and limitations. The old 0.2 link ROM register addresses conflict with the current VRAM and CHR registers; rebuild them using `SPS_LINK_DATA` and `SPS_LINK_STATUS` in `scs.inc`. The SPS side is unchanged. Reads return 0 if disabled or empty. Do not use the configured bit as a connection handshake. Always provide a timeout or cancellation mechanism in production cartridges. The link adapter does not generate interrupts.

```asm
.include "../scs.inc"
.org $F800
loop: LDA SPS_LINK_STATUS
 AND #1
 BEQ loop
 LDA SPS_LINK_DATA
 EOR #$FF
 STA SPS_LINK_DATA
 JMP loop
.org $FFFA
.word loop,loop,loop
```

Build: `python3 scsbuild.py asm examples/link_echo.asm --rom-size 2 -o examples/link_echo.scs`. The demo intentionally waits indefinitely, unlike a production program. The host reserves controller 2 and reads of PAD2 return zero while the link is configured. Controller 1 is unaffected. The I/O overlay must be enabled.


### 19. Converting and embedding images

Use `scsimg.py` (requires Pillow) to turn PNG/JPEG/BMP/WebP and other Pillow-readable images into SCS graphics assets. It supports background tile modes `$02/$03`, packed bitmap modes `$04–$0F`, and MIM modes `$10–$13`. Text modes `$00/$01` remain character-cell formats rather than direct pixel-image formats. The optional graphical interface is `python3 scsimg.py --gui`.

```sh
python3 scsimg.py convert logo.png logo-m6.scimg --mode 6 --preview logo-preview.png
python3 scsimg.py convert logo.png logo-m6.bin --mode 6 --raw
```

The first command creates a `.scimg` developer-side container with dimensions, mode, bit depth, palette prefix and CRC-32. It is not a `.scs` cartridge and the CPU does not load it directly. The second writes only the image bytes into `logo-m6.bin` and writes `logo-m6.pal` alongside it. The palette file contains master-palette indexes for `$3FF0` onward, in pixel-index order. For 8-bpp bitmaps, the image bytes already are master-palette indexes and there is no separate palette file. For tile modes `$02/$03`, `--raw` emits a complete 8192-byte VRAM image containing tile patterns, the 32×32 map and background palette bytes. For MIM modes it emits the 10-bit instruction stream.

Store larger converted assets in CHR ROM or a mapped PRG bank, then copy them to VRAM using the selected VRAM bank. Do not assume a large bitmap fits in a 2/4/8 KiB mapperless PRG image; the SCS game executable and its assets must fit the chosen cartridge's PRG/CHR limits. `.incbin` embeds asset bytes into the assembled source, but the program still has to copy them to video memory and initialize `$3FF0–$3FFF` when an indexed bitmap mode needs a separate palette.

The image converter supports up to 1,024 unique 8×8 patterns for tile modes `$02/$03`. The first 256 patterns are written to the 8 KiB VRAM image; any additional patterns are stored in one 16 KiB CHR bank embedded in the `.scimg` asset. With `--raw`, the converter writes the companion `.chr` file. This is one selected bank of the shared character set; additional cartridge CHR pages can be selected with `CHR_TILE_BANK`. MIM conversion is stateful and greedy; its preview models the current provisional MIM encoder with the selected assumed outer-saturation value. See `docs/IMAGES.md` for the complete `.scimg` header and converter options. `examples/image_mode6.asm` loads the included converted logo; `make test-image` tests the packer and runs that cartridge through the native CPU/video implementation.
