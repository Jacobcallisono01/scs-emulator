# SCS Emulator 0.7.1 — save states and sprite-atlas conversion

This update addresses two developer-facing omissions documented in the 0.7.0 manual. The 8 KiB standard VRAM design, shared background/sprite character set, 10-bit Mode 2/3 tile IDs, 400 sprite slots and 16-per-scanline selection limit are unchanged.

## Host save states

- F9 quick-saves and F10 quick-loads.
- With a cartridge loaded, the state path is `<cartridge>.state`; without a cartridge, it is `scs-quick.state` in the current directory.
- State includes CPU, RAM, VRAM, loaded PRG/CHR, cassette contents and position, SAS state, Maxia private state, raster timing and frame buffers.
- The format uses a CRC-32, validates its version, structure size and member offsets, and writes through a temporary file followed by atomic rename.
- Save states are same-build/ABI artifacts, not a portable archival format.

## Sprite-atlas tooling

`scsimg.py sprites` slices a transparent grid atlas into animation frames, quantizes visible pixels to the selected SCS master palette, creates deduplicated Mode 2/3 8x8 patterns, and emits a JSON manifest plus writable pattern bytes, one 16 KiB CHR page, sprite palette bytes and an optional PNG preview. `--tile-base` reserves a region in the shared 10-bit background/sprite character set. Each frame is checked against the documented 400-entry and 16-per-scanline limits.

The tool requires explicit grid-cell dimensions. Arbitrary image segmentation, runtime sprite positioning and animation playback remain the game's responsibility.

## Other documented future work

The following remain unimplemented because the current specification does not define enough behavior to reproduce them faithfully, or they require a separate larger project: a real SakuBASIC ROM, cartridge FPU, full Maxia 3D/transforms/texture mapping and additional blit/line commands, cycle-timed VRAM contention, cycle-accurate NTSC/PAL and TVStat/Sakuradio behavior, physical cassette waveform encoding, and exhaustive 65C02 verification. The existing Maxia clear/depth-triangle prototype and byte-oriented cassette device remain as documented in the assembly manual.

## Validation

- Native clean build.
- Full `make test` suite, including SCS core/CHR tests, SDL controller tests, image-converter tests and save-state round-trip/CRC-rejection test.
- Sprite-atlas converter tests for deduplication, palette output, tile IDs spanning VRAM and CHR, and scanline-limit rejection.
