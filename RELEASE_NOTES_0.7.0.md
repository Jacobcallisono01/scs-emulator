# SCS Emulator 0.7.0 — shared extended character graphics

This release extends Mode 2 and Mode 3 from 256 writable pattern IDs to one shared 10-bit logical character set. Backgrounds and sprites use the same IDs and the same CHR mapping; there are no separate background and sprite character ROMs.

## Character-pattern address space

- `$000–$0FF`: the original 256 writable 8×8 patterns in VRAM. Mode 2 patterns are 8 bytes each; Mode 3 patterns are 16 bytes each.
- `$100–$3FF`: 768 patterns read directly from the selected 16 KiB CHR ROM page. A cartridge may contain multiple pages; write `CHR_TILE_BANK` to select a page. One page's high-ID window is visible at a time.
- Both the background tilemap and the 400 sprite slots use this same selected CHR page. The first 16 enabled sprites intersecting each scanline rule is unchanged.
- CHR reads are direct. Selecting a page does not copy tile bytes into VRAM or consume emulated CPU cycles. The renderer samples the current mapping at scanline start, so a change affects subsequent scanlines.

## Tile-ID encoding

- Background map entries remain two bytes. The tile's low eight bits are in byte 0; attribute bits 3–4 hold tile-ID bits 8–9. Attribute bits 0–2 continue to select the background palette.
- Sprite entries remain four bytes (`X`, `Y`, tile low byte, original attribute). The upper two bits for each sprite are stored in a side table at physical VRAM `$1E80–$1EE3`, four sprites per byte. Sprite flip, priority, palette and enable bits keep their original meanings.
- `$3FD5` still reads back installed VRAM size in KiB. Writes to the same address select the CHR page (`CHR_TILE_BANK`). The CPU byte-read CHR pointer registers `$3FD6/$3FD7/$3FDF` and `$3FD8` are unchanged.

## VRAM and compatibility

The standard 8 KiB VRAM model is preserved. The active pattern space is 256 writable VRAM patterns plus 768 directly mapped CHR patterns. The 400 sprite slots, 16-per-scanline limit, 32×32 background map, palette locations, sprite record layout and all existing low 8-bit tile assets remain compatible. Additional cartridge CHR pages expand the total collection available to a game, but not the number of CHR-backed IDs visible in one selected page.

## Asset tools

- `scsbuild.py asm` and `scsbuild.py pack` accept repeated `--chr` arguments. The files are concatenated byte-for-byte in the order supplied and become one cartridge CHR image. No boundary padding is inserted; pad files to multiples of 16 KiB when a later file must start on a new bank.
- `scsimg.py` can encode up to 1,024 unique patterns for Mode 2/3. Its `.scimg` container uses version 2 when extended CHR data is required; version 1 assets remain readable.
- `scsimg.py convert ... --raw` writes the 8 KiB VRAM image and, when extended patterns are present, a companion 16 KiB `.chr` file. `--chr-out` chooses a different companion path. `extract` also extracts the CHR bank.

Example:

```sh
python3 scsimg.py convert stage.png stage.scimg --mode 3 --preview stage-preview.png
python3 scsimg.py extract stage.scimg stage-vram.bin
python3 scsbuild.py pack game.bin --chr common-16k-aligned.chr --chr stage-vram.chr -o game.scs
```

The game still needs to copy the extracted 8 KiB VRAM payload to the appropriate VRAM locations before displaying the converted scene. The cartridge must include the companion CHR bytes, and software must select the appropriate `CHR_TILE_BANK` when using additional pages.

## Validation

The clean native build and `make test`, `make test-image`, `make test-audio` and `make test-link` targets pass. Tests cover Mode 2/3 high background IDs, high sprite IDs, the full 10-bit index range, writable VRAM fallback, CHR page changes and wrapping, retained VRAM-size readback, multi-file CHR packing, an 800-pattern image, SCIM v2 export/extraction and previews. The native core tests also pass under AddressSanitizer and UndefinedBehaviorSanitizer.

This is emulator behavior for the SCS software model; no physical SCS hardware or actual cartridge board has been tested.
