# Sakuriel Computer System emulator — prototype 0.2

Native C/X11 program. No Wine, Waydroid, ROM downloads, or Python runtime required for the emulator itself. This is a first hardware sandbox, not a complete SCS implementation.

## Debian build and run

```sh
sudo apt install build-essential libx11-dev
make
make test
./scs
./scs examples/demo.rom
```

The example cartridge is included; `python3 examples/make_cart.py` regenerates it. No prebuilt executable is shipped. X11 or XWayland must be available. `make test` is run from this directory. F1/F2 select previous/next display preview (stops cartridge execution); F3 redraws preview; F4 restarts the cartridge supplied on the command line; F5 pauses/resumes CPU; Esc exits. F6 single-steps (pauses); F7 advances to the next frame boundary (pauses). Window resize preserves 256:200 pixel-grid proportions with black bars. Arrows, Z, X, Enter and right Shift simulate controller 1. WASD, F, G, T and R simulate controller 2. Linux joystick devices /dev/input/js0 and js1 are opened at launch if readable; axes 0/1, buttons 0/1/7/6 map to direction, A/B/Start/Select. No device-specific mapping, D-pad hats or hotplug yet. Keyboard ASCII input and mouse position/buttons are mapped to provisional registers. Physical controller support is not hardware-tested.

## Implemented hardware assumptions

- 65C02 instruction-level interpreter, nominal 14 MHz budget / 60 Hz. No bus-cycle accuracy; CPU timing, decimal arithmetic and interrupts are not exhaustively validated. Raster IRQ and vblank NMI are now generated. Host may run slower than target.
- 8 KiB work RAM, 64 KiB physical VRAM accessed in eight 8 KiB banks. The 64 KiB choice enables Mode F and is a prototype assumption. Cartridge reads at $4000–$FFFF. Raw ROMs 4–49152 bytes are right-aligned to $FFFF; smaller ROMs are not mirrored. Vectors are at standard 65C02 locations. No cartridge mapper yet.
- No POST. Cartridge resets directly. Without cartridge the UI shows a **host-side display preview**, not a functioning SakuBASIC ROM. The real BASIC interpreter and no-cartridge ROM selection are future work.
- All 16 mode renderers, with shared composite palette approximation. Color indices are LLLCCCCC; chroma 0 is gray, 1–16 inner wheel and 17–31 outer wheel, with provisional amplitudes and phases. RGB conversion clips values; physical NTSC encoding, artifacting and TV behavior are not emulated.
- 1bpp text glyphs with independent 8-bit foreground/background; Mode 0 uses the supplied scs1.bin unchanged (256 glyphs, 8 bytes each, MSB-left). Mode 1 uses scs1-narrow.bin, an automatically thinned adaptation with identical code positions and six active high bits per row; it is not manually redrawn. Both fonts are compiled into font.h.
- Sprite modes use 8x8 patterns, a 32x32 scroll map, 400 entries, 16 selected per line, shared backdrop, 8 background and 8 sprite palettes. Normal graphics are sampled at the start of each scanline during cartridge execution. Lower-index opaque sprite pixels win before background priority is applied. Direct-color beam racing uses separate control registers.
- Audio, cassette I/O, cartridge FPU, cartridge mappers, cycle-timed VRAM contention, save states and real SakuBASIC are not implemented.

## Provisional CPU I/O map (hex)

| Address | Function |
|---|---|
| 0000–1FFF | work RAM |
| 2000–3FFF | current 8 KiB VRAM bank |
| 3FC0–3FFF | I/O overlay when enabled (default on reset) |
| 4000 write | I/O overlay enable, bit 0; reads still return cartridge ROM |
| 4000–FFFF read | raw cartridge ROM |
| 3FC0 | SCREEN mode 0–F; clears active display storage and scroll registers |
| 3FC1 | CPU VRAM bank (0–7) |
| 3FC2 / 3FC3 | scroll X / Y (sprite modes) |
| 3FC4 | keyboard FIFO pop, zero when empty |
| 3FC5 | keyboard available |
| 3FC6 | controller 1 bits U,D,L,R,Z,X,Start,Select from low to high |
| 3FC7 | controller 2, same bit layout |
| 3FC8 / 3FC9 | mouse X / Y |
| 3FCA | mouse buttons left/middle/right in bits 0–2 |

The overlay is necessary to keep full RAM and ROM address ranges: write zero to $4000 to access the final 64 bytes of the selected VRAM bank, then write one to restore register access. This is an emulator design proposal, not a finalized hardware spec. ROM writes other than $4000 are ignored. Register accesses are instruction-level, not cycle-level.

## Physical VRAM layout

Text: 3 bytes per cell (code, foreground, background), row-major. Mode 0 32x25 (8x8), Mode 1 40x25 (6x8) centered with 8-pixel borders.

Modes 2/3: patterns $0000–$0FFF (256 patterns, 8 or 16 bytes each, planar bytes interleaved by row); map $1000–$17FF (tile number, palette 0–7); sprites $1800–$1E3F (X,Y,tile,attribute); palette $1E40–$1E70 (shared backdrop, 24 background colors, 24 sprite colors). Attribute PPPVHBE uses bits 7–5 palette, bit 4 vertical flip, bit 3 horizontal flip, bit 2 behind nonzero background, bit 1 reserved, bit 0 enable. First 16 enabled entries intersecting a scanline are selected; lower indices have priority. 1bpp uses only the first foreground color of each palette.

Modes 4–F: linear, packed, row-major MSB-first pixels starting at physical VRAM 0. Modes 4–7 = 128x100, 8–B = 128x200, C–F = 256x200. Low two mode bits select 1,2,4,8 bpp. Low-depth palette is at $FF00–$FF0F. 8bpp uses the master palette directly. Lower-resolution modes scale to 256x200.

## Example cartridge

`examples/demo.rom` is an 8 KiB machine-code cartridge mapped to $E000–$FFFF. It switches to mode F, writes 31 rows into bank zero and stops via STP. The rest of the display stays clear. It demonstrates cartridge reset, CPU instructions, mode register and video RAM writes, not a game.

## New raster register map (provisional)

All addresses require the existing I/O overlay. Beam mode is independent of the sixteen SCREEN modes.

| Address | Access | Meaning |
|---|---|---|
| 3FCB | R | beam X, 0–255; 255 during horizontal blank |
| 3FCC | R | beam Y low byte |
| 3FCD | R | status: bit 0 Y bit 8; bit 1 HBLANK; bit 2 VBLANK; bit 7 raster IRQ pending |
| 3FCE | W | WSYNC: finish instruction, advance to next scanline boundary (no extra wait if already there) |
| 3FCF | R/W | direct master color index |
| 3FD0 | R/W | bit 0 enables direct-color output over normal graphics |
| 3FD1 | R/W | raster IRQ target Y low |
| 3FD2 | R/W | raster IRQ target Y high bit 0 |
| 3FD3 | R/W | bit 0 raster IRQ enable; bit 1 vblank NMI enable |
| 3FD4 | W | acknowledge raster IRQ |

Provisional timing: 890 clocks/line, 262 lines/frame, visible lines 0–199, active horizontal cycles 0–639. 233180 clocks/frame (~60.04 Hz at 14 MHz). Normal mode samples VRAM and scroll at line start; direct beam color/control writes latch at instruction end, not at individual bus cycles. WSYNC advances video while CPU is suspended. CPU STP stops instructions but video continues. These are not exact NTSC timings; no analog waveform simulation. No zero-page fast beam register is assigned, so arbitrary immediate color writes through the current absolute I/O register take six cycles, not five. 128 independent arbitrary pixels per line is not guaranteed. No beam sprite overlay yet.

Run `./scs examples/beam.rom` to see the 65C02 change the beam color partway through each scanline, and restore the first color in blanking. `python3 examples/make_beam.py` rebuilds the cartridge.

## Verification and next milestones

`make test` checks all 16 previews, bank overlay, CPU smoke program, original cartridge, all 256 glyphs of each font against its binary, palette initialization, sprite priority, 400 sprites / 16 per scanline, beam cartridge output, IRQ/NMI generation and WSYNC. These are targeted tests, not a complete 65C02 conformance suite. Next: SakuBASIC ROM, audio, cassette, mapper and more CPU timing tests. No actual hardware or Debian 13-specific device testing was performed.
