# SCS Emulator 0.7.1 — shared CHR, save states and sprite-atlas tools

Based on the SCS Emulator 0.6.3 native C/X11 source. This update adds a shared 10-bit Mode 2/3 character set backed by writable VRAM patterns and directly fetched CHR ROM banks, plus 1,024-pattern image conversion and repeatable CHR inputs in the cartridge packer. It also retains SDL2 GameController support, generic joystick fallback, two-player hot-plug handling, the existing 20 SVS modes, SAS audio, Maxia prototype, mapper support, raw cassette support, persistent display settings and SPS link support. See [the assembly manual](docs/ASSEMBLY.md), [controller support guide](docs/GAMEPAD_SUPPORT.md), [image converter guide](docs/IMAGES.md), [physical chassis direction](docs/HARDWARE_DESIGN.md) and [SPS link protocol](LINK_PROTOCOL.md).

## 0.7.1 save states and sprite-atlas conversion

- F9 writes a quick save beside the loaded cartridge as `<cartridge>.state`; with no cartridge it writes `scs-quick.state` in the current directory. F10 restores that file. Save states include CPU, RAM, VRAM, PRG/CHR, tape, SAS, Maxia, raster and display state, and use a checksum plus atomic replacement.
- Save-state files are currently tied to the exact emulator structure/build and host ABI recorded in the file header; they are not promised to be portable between emulator versions or architectures.
- `scsimg.py sprites` converts a transparent, grid-aligned sprite sheet into a JSON animation-frame manifest, deduplicated Mode 2/3 8×8 tile patterns, a writable-pattern payload, one 16 KiB CHR page, a sprite-palette payload, and an optional preview. It honors the 400-entry and 16-per-scanline hardware limits for each frame.

## 0.7.0 shared 10-bit character set

- Mode 2 and Mode 3 now share one 10-bit character-pattern address space for both background and sprites. IDs `$000–$0FF` use the existing writable pattern area in VRAM; IDs `$100–$3FF` read directly from a selected 16 KiB CHR ROM page.
- Background tilemap attributes use bits 3–4 for tile ID bits 8–9; palette selection remains in bits 0–2. Sprite records keep their original four-byte layout; the upper two tile-ID bits for 400 sprite slots are stored in `$1E80–$1EE3`. The 400-slot / 16-per-scanline sprite limits are unchanged.
- `$3FD5` remains the read-only VRAM-capacity register; writes select `CHR_TILE_BANK`. A bank switch changes the shared high tile-ID window for subsequent scanlines without copying CHR bytes through the CPU.
- `scsbuild.py` accepts repeated `--chr` arguments and concatenates the supplied CHR images byte-for-byte in order. Pad earlier files to 16 KiB boundaries when a later file must begin in a new bank. `scsimg.py` can encode up to 1,024 distinct tile patterns; raw tile conversion writes a companion `.chr` file whenever patterns exceed the 256 VRAM-resident slots.
- The standard 8 KiB VRAM configuration is retained. Expanded tile variety comes from cartridge CHR ROM; only 768 CHR-backed pattern slots are visible at once alongside the 256 writable VRAM patterns.

## 0.7.0 multi-controller input

- SDL2 GameController is the preferred backend and is loaded dynamically at runtime. SDL development headers and SDL link-time dependencies are not required to build SCS; the SDL2 runtime library is optional at runtime.
- Up to two host controllers are assigned to SCS controller ports 1 and 2. SDL device discovery is refreshed periodically while the emulator runs, so connected and disconnected devices can be detected without restarting.
- SDL's standardized logical **A**, **B**, **X**, **Back**, **Start** and **D-pad** controls map to the SCS inputs. The emulator explicitly enables SDL2's button-label mode so mapped controllers report their printed face-button labels (important for Nintendo-style A/B layouts). Logical X is the player-one heart button at `$3FDE`; player two's X does not assert player one's heart register.
- The left analog stick also acts as a digital D-pad. Unmapped SDL joysticks have a conventional raw button/hat/axis fallback; legacy `/dev/input/js*` devices remain available as a fallback.
- `./scs --list-gamepads` prints the detected devices and selected backend. Set `SCS_GAMEPAD_BACKEND=linux-js` to force the legacy Linux joystick backend.
- SDL custom mappings can be supplied with `SDL_GAMECONTROLLERCONFIG` or `SDL_GAMECONTROLLERCONFIG_FILE`. The mapping must describe the actual controller's raw controls; physical button labels vary by manufacturer.
- Keyboard mappings remain available. Player 1 uses arrows, `Z` for A, `X` for B, Enter for Start, right Shift for Select, and `C` for heart. Player 2 uses WASD, `F` for A, `G` for B, `T` for Start and `R` for Select.
- `$3FC6–$3FC7` controller bytes and the read-only `$3FDE` heart input are unchanged. No SCS cartridge or CPU register changes are required.

## 0.6.2 heart-button input (retained)

- Added the player-one heart-shaped action button as a read-only one-bit input at `$3FDE` (`PAD1_HEART`, bit 0).
- Host keyboard mapping: hold `C` for the heart button; existing arrows, `Z`, `X`, Enter and right Shift remain unchanged.
- The keyboard-held state clears on focus loss; `$3FDE` remains read-only and writes are ignored.

## 0.6.1 compatibility fix

- Fixed MIM image conversion on Pillow installations without `Image.get_flattened_data()`.
- The encoder now uses `Image.load()` / pixel access, avoiding the unsupported method and a redundant frame-sized RGB tuple list.
- Added a regression test which simulates the exact `AttributeError` and verifies conversion in all four MIM modes (`$10`–`$13`).

## New in 0.6

- `scsimg.py` converts common image files to SVS modes 2–3, 4–F and 10–13 using the supplied 256-color `SCS-master-palette.rgb` palette. Tile modes support up to 1,024 unique 8×8 patterns through one shared VRAM/CHR character set; the other modes support packed bitmap graphics and 10-bit MIM pixels.
- `.scimg` version-1 asset container with mode/geometry metadata and CRC-32; `--raw` outputs VRAM bytes and a separate bitmap palette file when required.
- Optional Tk graphical converter (`python3 scsimg.py --gui`) and command-line convert/info/extract/preview operations.
- 6502 manual now includes the image asset pipeline and loader considerations.
- `docs/HARDWARE_DESIGN.md` records the Famicom-style top-loading chassis direction and the Japan/US/Europe case colors, plus the downstream European NTSC-to-PAL video stage. These are design notes, not a mechanical or electrical manufacturing specification.
- `make test-image` runs converter-specific tests and boots the bundled Mode 6 image-loading cartridge; `python3-pil` is an optional dependency for image conversion only.


- Rev. E SPS controller-port-2 adapter; UDP byte transport compatible with SPS 0.3 and SPS Potaburu. New SCS register addresses `$3FEE` (data) and `$3FEF` (status), **not** the obsolete 0.2 link addresses `$3FD5/$3FD6`, which are now occupied by VRAM_SIZE and CHR_LO. Old SCS link ROMs must be rebuilt. SPS ROMs do not need changes.
- F8 Settings has left-clickable Connect / change SPS peer and Disconnect buttons, with typed IPv4 address entry. J opens the peer prompt; U disconnects. Peer configuration is session-only, not persisted. Status means configured, not verified peer presence.
- ALSA remains the default host audio backend when available, with SDL2 fallback. `SCS_AUDIO_BACKEND=sdl` selects SDL2 explicitly; `SCS_NO_AUDIO=1` disables host playback. Pause clears pending audio; ALSA partial writes are handled. SDL2 queue latency is bounded.
- Raw/unmapped cartridge loads now update PRG size metadata instead of retaining a previous mapped cartridge's size.
- `run-termux.sh` is a native Termux launcher. On Termux install `x11-repo`, `clang`, `make`, `libx11`, `python`, and `termux-x11-nightly`; install the Termux:X11 Android APK separately. Start `termux-x11 :1 &`, then `sh run-termux.sh examples/sas.scs`. SDL2 audio requires an installed SDL2-compatible library and working audio driver (e.g. PulseAudio). Native Android app is not part of this SCS release. Device testing remains outstanding.

## Image conversion

Install Pillow (and Tk for the optional GUI):

```sh
sudo apt install python3-pil python3-tk
python3 scsimg.py --gui
```

CLI example for a 128×100 16-color bitmap:

```sh
python3 scsimg.py convert artwork.png artwork-mode6.scimg --mode 6 --preview artwork-preview.png
```

Extract only the data the game copies into VRAM, plus its master-palette index table:

```sh
python3 scsimg.py convert artwork.png artwork-mode6.bin --mode 6 --raw
```

See [docs/IMAGES.md](docs/IMAGES.md) for tile and MIM modes, palette handling, `.scimg` format and assembly integration. `.scimg` is a developer-side asset container, not a bootable `.scs` cartridge. `examples/image_mode6.asm` is a complete 8 KiB cartridge that loads the bundled converted Jacobcallisono logo into Mode 6.

## Quick link test

```sh
make
make test
make test-link
# Optional cross-system test with an extracted SPS 0.3 SDK:
make test-link SPS_DIR=/path/to/SPS_0.3
SCS_LINK_PEER=127.0.0.1 ./scs examples/link_echo.scs
```

In the SPS SDK directory: `python3 sps.py examples/link.rom --revision E --link-peer 127.0.0.1`. The demo exchanges A5 -> 5A. For two devices use a trusted LAN, set each peer to the other device's IPv4 address and bind to a suitable local interface. UDP ports are 40405 (SCS), 40404 (SPS). The emulator does not implement physical electrical cable timing, real save transfers or authentication. The SCS link echo example intentionally has no gameplay display.

`make test-audio` tests SDL2 with its dummy driver. See TESTING.txt for the verification record. SakuBASIC, full CPU conformance and physical hardware are still incomplete.

---

# SCS Emulator 0.4 — Native C update

Read **[6502 / 65C02 Assembly Programming Manual](docs/ASSEMBLY.md)** for the current complete SDK and register guide. This release extends the supplied 0.3.1 native code. New: six-channel SAS synthesis with optional ALSA output and offline `--wav CART FRAMES OUT.wav`; persistent host settings; optional live settings window; independent saturation; unsaved raw cassette safeguards. Example `examples/sas.scs` runs on 8 KiB VRAM. `SCS_NO_AUDIO=1` disables host audio; no ALSA headers required. See manual for current SAS registers and limitations. The following original README is retained for historical context; its statements that audio is unimplemented, settings are session-only and always pause emulation are superseded.

# Sakuriel Computer System emulator — prototype 0.3.1

Native C/X11 program. No Wine, Waydroid, ROM downloads, or Python runtime required for the emulator itself (SDK uses Python 3). This is a first hardware sandbox, not a complete SCS implementation.

## Debian build and run

```sh
sudo apt install build-essential libx11-dev python3
make
make test
./scs
./scs examples/demo.rom
```

The example cartridge is included; `python3 examples/make_cart.py` regenerates it. No prebuilt executable is shipped. X11 or XWayland must be available. `make test` is run from this directory. F1/F2 select previous/next display preview (stops cartridge execution); F3 redraws preview; F4 restarts the most recently opened cartridge; F5 pauses/resumes CPU; Esc exits. F8 opens a separate native X11 Settings window (Esc closes it). F6 single-steps (pauses); F7 advances to the next frame boundary (pauses). Window resize preserves 256:200 pixel-grid proportions with black bars. SDL2 GameController is the preferred physical-controller backend; it normalizes supported Xbox, PlayStation, Switch Pro, 8BitDo and other mapped controllers to the same logical controls. Up to two devices are detected and hot-plugged into SCS ports 1 and 2. Use `./scs --list-gamepads` to inspect devices. Unmapped SDL joysticks use a conventional raw-button/hat/left-stick fallback; Linux `/dev/input/js*` remains a fallback and can be forced with `SCS_GAMEPAD_BACKEND=linux-js`. SDL mappings may be overridden with `SDL_GAMECONTROLLERCONFIG` or `SDL_GAMECONTROLLERCONFIG_FILE`. Keyboard fallback: player 1 arrows/Z/X/Enter/right Shift and C for heart; player 2 WASD/F/G/T/R. The player-one heart action button is separate at `$3FDE` and is not part of either eight-bit controller register. CHR character ROM files may be concatenated by repeating `--chr` on `scsbuild.py`; each 16 KiB page is one bank for Mode 2/3 extended tile IDs. Physical controllers still need testing on the user's actual hardware.

## Implemented hardware assumptions

- 65C02 instruction-level interpreter, nominal 14 MHz budget / 60 Hz. No bus-cycle accuracy; CPU timing, decimal arithmetic and interrupts are not exhaustively validated. Raster IRQ and vblank NMI are now generated. Host may run slower than target.
- 8 KiB work RAM, 8/16/32/64 KiB physical VRAM, selected in F8 settings, accessed in 8 KiB banks. Default 64 KiB. Unsupported modes are rejected with status bit 6. Cartridge reads at $4000–$FFFF. Raw ROMs 4–49152 bytes are right-aligned to $FFFF; smaller ROMs are not mirrored. Vectors are at standard 65C02 locations. New .scs packages support five provisional mappers.
- No POST. Cartridge resets directly. Without cartridge the UI shows a **host-side display preview**, not a functioning SakuBASIC ROM. The real BASIC interpreter and no-cartridge ROM selection are future work.
- All 20 mode renderers, with the supplied 256-entry RGB palette at factory settings. Color indices are LLLCCCCC; chroma 0 is gray, 1–15 inner wheel and 16–31 outer wheel in the adjustable approximation. Host-only B/W and saturation controls default to Color, .42, .82. RGB conversion clips values; physical NTSC encoding, artifacting and TV behavior are not emulated.
- 1bpp text glyphs with independent 8-bit foreground/background; Mode 0 uses the supplied scs1.bin unchanged (256 glyphs, 8 bytes each, MSB-left). Mode 1 uses scs1-narrow.bin, an automatically thinned adaptation with identical code positions and six active high bits per row; it is not manually redrawn. Both fonts are compiled into font.h.
- Sprite modes use 8x8 patterns, a 32x32 scroll map, 400 entries, 16 selected per line, shared backdrop, 8 background and 8 sprite palettes. Normal graphics are sampled at the start of each scanline during cartridge execution. Lower-index opaque sprite pixels win before background priority is applied. Direct-color beam racing uses separate control registers.
- Cartridge FPU, full Maxia acceleration, cycle-timed VRAM contention and real SakuBASIC are not implemented. Save states are host-side and sprite-atlas extraction is developer tooling; neither changes the SCS hardware register map.

## Provisional CPU I/O map (hex)

| Address | Function |
|---|---|
| 0000–1FFF | work RAM |
| 2000–3FFF | current 8 KiB VRAM bank |
| 3FC0–3FFF | I/O overlay when enabled (default on reset) |
| 4000 write | I/O overlay enable, bit 0; reads still return cartridge ROM |
| 4000–FFFF read | raw cartridge ROM |
| 3FC0 | SCREEN mode 00–13; clears active display storage and scroll registers |
| 3FC1 | CPU VRAM bank (0–7) |
| 3FC2 / 3FC3 | scroll X / Y (sprite modes) |
| 3FC4 | keyboard FIFO pop, zero when empty |
| 3FC5 | keyboard available |
| 3FC6 | controller 1 bits Up,Down,Left,Right,A,B,Start,Select from low to high |
| 3FC7 | controller 2, same bit layout |
| 3FC8 / 3FC9 | mouse X / Y |
| 3FCA | mouse buttons left/middle/right in bits 0–2 |
| 3FDE | read-only player-one heart action button; bit 0 is active while pressed |

The overlay is necessary to keep full RAM and ROM address ranges: write zero to $4000 to access the final 64 bytes of the selected VRAM bank, then write one to restore register access. This is an emulator design proposal, not a finalized hardware spec. ROM writes other than $4000 are ignored. Register accesses are instruction-level, not cycle-level.

## Physical VRAM layout

Text: 4 bytes per cell (code, foreground, background, attributes: bit 0 blink, bit 1 underline), row-major. Raw legacy .rom files retain the original 3-byte layout. Mode 0 32x25 (8x8), Mode 1 40x25 (6x8) centered with 8-pixel borders.

Modes 2/3: patterns $0000–$0FFF (256 writable patterns, 8 or 16 bytes each); one shared 10-bit character set adds IDs $100–$3FF from the selected 16 KiB CHR bank; map $1000–$17FF (tile low byte, palette bits 0–2 and upper tile ID bits 8–9 in attribute bits 3–4); sprites $1800–$1E3F (X,Y,tile,attribute), with two upper tile ID bits per sprite in $1E80–$1EE3. The background and sprites share the same character IDs. Palette is $1E40–$1E70 (shared backdrop, 24 background colors, 24 sprite colors). Sprite attribute PPPVHBE uses bits 7–5 palette, bit 4 vertical flip, bit 3 horizontal flip, bit 2 behind nonzero background, bit 1 reserved, bit 0 enable. First 16 enabled entries intersecting a scanline are selected; lower indices have priority. 1bpp uses only the first foreground color of each palette.

Modes 4–F: linear, packed, row-major MSB-first pixels starting at physical VRAM 0. Modes 4–7 = 128x100, 8–B = 128x200, C–F = 256x200. Low two mode bits select 1,2,4,8 bpp. Low-depth palette is in $3FF0–$3FFF registers for .scs and previews (also legacy .rom at lower VRAM sizes). Legacy raw .rom at 64 KiB uses physical $FF00–$FF0F. 8bpp uses the master palette directly. Lower-resolution modes scale to 256x200.

## Example cartridge

`examples/demo.rom` is an 8 KiB machine-code cartridge mapped to $E000–$FFFF. It switches to mode F, writes 31 rows into bank zero and stops via STP. The rest of the display stays clear. It demonstrates cartridge reset, CPU instructions, mode register and video RAM writes, not a game.

## New raster register map (provisional)

All addresses require the existing I/O overlay. Beam mode is independent of the twenty SCREEN modes.

| Address | Access | Meaning |
|---|---|---|
| 3FCB | R | beam X, 0–255; 255 during horizontal blank |
| 3FCC | R | beam Y low byte |
| 3FCD | R | status: bit 0 Y bit 8; bit 1 HBLANK; bit 2 VBLANK; bit 6 rejected mode; bit 7 raster IRQ pending |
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

`make test` checks all 20 previews, bank overlay, CPU smoke program, original cartridge, all 256 glyphs of each font against its binary, palette initialization, sprite priority, 400 sprites / 16 per scanline, beam cartridge output, IRQ/NMI generation and WSYNC. These are targeted tests, not a complete 65C02 conformance suite. New tests cover .scs, mapper/CHR, raw cassette, attributes, VRAM limits, MIM and Maxia. Next: SakuBASIC ROM, audio, more CPU timing tests and finalized hardware interfaces. No actual hardware or Debian 13-specific device testing was performed.

## New settings and cassette controls

F8 opens a separate native X11 Settings window with clickable VRAM buttons, Color/B/W buttons, draggable saturation sliders, cassette controls and a typed path field. The emulator display remains visible and emulation is temporarily suspended while settings is open. Close, F8, Escape (outside path entry), or the window manager close button returns to the emulator; the prior CPU pause state is retained. 1–4 set VRAM to 8/16/32/64 KiB and reset the active cartridge; B toggles B/W; I/K and O/L adjust inner and outer saturation; D restores factory defaults. C opens a cartridge by typed path (or click Open cartridge). File paths are typed into the settings window, not a filesystem browser. T mounts a raw `.cas` (initially protected); N creates a blank recordable tape (eject first); W toggles recording protection; R rewinds; S saves to a typed path; E ejects (save first). Enter confirms path, Escape cancels. Settings are session-only. Clicking the already-selected VRAM capacity does not reset the cartridge. Use F4 to restart a cassette demonstration after mounting/new tape. Tape data is raw bytes, no WAV, header or pulse timing; 4 MiB host limit. Keyboard/controller and mouse registers from 0.2 are retained.

## Small cartridges (2, 4 and 8 KiB)

The mapperless loader already supported these sizes. They are now regression-tested in both raw `.rom` and packaged `.scs` form, including execution on 8 KiB VRAM. Mapperless ROM is right-aligned; unpopulated cartridge addresses read FF, not mirrored. The reset vector remains at $FFFC/$FFFD.

| PRG capacity | CPU mapping | Packaged size (no CHR) |
|---|---|---|
| 2 KiB | $F800–$FFFF | 2080 bytes |
| 4 KiB | $F000–$FFFF | 4128 bytes |
| 8 KiB | $E000–$FFFF | 8224 bytes |

The assembler now selects the smallest fitting mapperless image from 2/4/8/16/32/48 KiB, or accepts `--rom-size` (in KiB). It does not relocate source: assemble code at the desired address and put the reset vector at $FFFC. It rejects programs outside the requested size. Mapped assemblies retain the previous 16/32/48 KiB automatic padding policy.

```
python3 scsbuild.py asm examples/tiny.asm --rom-size 2 -o tiny.scs
./scs tiny.scs
./scs examples/tiny4.scs
./scs examples/tiny8.scs
```

## SDK

```
python3 scsbuild.py asm examples/hello.asm -o hello.scs
./scs hello.scs
python3 scsbuild.py pack program.bin --chr graphics-a.chr --chr graphics-b.chr --mapper AXA23 -o game.scs
python3 scsbuild.py info game.scs
python3 scsbuild.py asm examples/maxia.asm --maxia -o triangle.scs
```

`scs.inc` defines registers. The assembler supports labels, standard 65C02 addressing and common directives; it is not a C compiler or multibank linker. The Python CPU module is included for its assembler opcode table; the emulator itself remains native C. `sas_audio.py` is a standalone provisional 2-bit DPCM encoder/decoder (FFmpeg required for encoding); SAS is not played by this emulator yet.

`.scs` format (provisional): 32-byte little-endian header: magic SCS followed by 0x1A, version 1, mapper ID, minimum VRAM KiB, flags (bit 0 Maxia), 32-bit PRG length, CHR length, CRC32 of payload, 12 reserved zero bytes. Payload is PRG then CHR. Raw .rom compatibility retained. Mapper IDs 0 NONE (48 KiB combined), 1 AXA23 (128 KiB each), 2 AXEI44 (256 KiB each), 3 AXAI62 (1 MiB combined), 4 MAXAI (2 MiB combined), 5 MAXAI2 (4 MiB combined). All five share provisional mapping: $4000–$7FFF and $8000–$BFFF banked in 16 KiB chunks, $C000–$FFFF fixed last bank. PRG padded on left to bank size. Bank registers are modulo bank count.

| Address | Meaning |
|---|---|
| 3FD5 | VRAM capacity in KiB, read-only |
| 3FD5 write | select 16 KiB CHR pattern bank (read continues to report VRAM size) |
| 3FD6/3FD7/3FDF | CHR byte address low/middle/high for CPU reads |
| 3FD8 | CHR read and increment; FF out of bounds |
| 3FD9/3FDA | PRG bank 0/1 |
| 3FDB | cassette status bit 0 inserted, 1 readable, 2 record enabled |
| 3FDC | cassette byte read/write, advances position |
| 3FDD | write 1 to rewind |
| 3FE0 | Maxia status bit 0 present, bit 7 busy; write 1 clear depth, 2 triangle |
| 3FE1–3FE9 | three screen-space XYZ vertices (unsigned bytes) |
| 3FEA | flat palette index |
| 3FF0–3FFF | bitmap palette, new format |

Maxia is an optional prototype, with asynchronous command delay (256/2048 CPU clocks) and depth-tested flat triangles in modes 4–F; no texture mapping, transformation, DMA contention or MIM acceleration. SVS handles mode/palette/scanout. MIM modes 10/11/12/13 have resolutions 256x200, 256x100, 128x200, 128x100, respectively. Proposed 10-bit MSB-first encoding: 2-bit operation, 8-bit operand; four pixels per five bytes. 00 loads a master color, 01 sets luma (6 bits), 10 sets phase (5 bits), 11 sets saturation (5 bits); state resets each logical scanline. 64,000/32,000/32,000/16,000 bytes. MIM modified colors and adjustable saturation are idealized RGB simulations, not calibrated analog output. The 65,536 codes are not necessarily unique RGB colors or simultaneously visible pixels.
