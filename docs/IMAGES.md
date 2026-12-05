# SCS Image Converter

`scsimg.py` converts ordinary images into graphics assets for the SCS SVS. It uses the 256-entry `SCS-master-palette.rgb` file from this directory, rather than an unrelated RGB or NES palette.

## Requirements

On Debian 13:

```sh
sudo apt install python3 python3-pil python3-tk
```

The command-line converter requires Pillow (`python3-pil`). The optional graphical interface also requires Tk (`python3-tk`).

The MIM encoder uses Pillow pixel access (`Image.load()`) rather than the newer `get_flattened_data()` API, so it also works with older Pillow versions that do not provide that method.

## Graphical interface

```sh
python3 scsimg.py --gui
```

Choose an image, select a hexadecimal SVS mode, set the resize and dithering options, choose an output `.scimg` filename and click **Convert image**. The preview shows the converted output at the selected mode's logical resolution.

## Command-line examples

Convert the supplied Jacobcallisono logo to 128×100 4-bpp Mode 6:

```sh
python3 scsimg.py convert logo-color.png logo-mode6.scimg --mode 6 --preview logo-mode6.png
```

Convert to full-resolution 8-bpp Mode F:

```sh
python3 scsimg.py convert artwork.png artwork-f.scimg --mode F
```

Convert to MIM Mode 10. MIM conversion assumes the factory outer saturation setting of 0.82; change it if preparing the image for a different physical knob setting:

```sh
python3 scsimg.py convert photo.png photo-mim.scimg --mode 10 --outer 0.82
```

Preserve the whole source image with letterboxing instead of cropping:

```sh
python3 scsimg.py convert artwork.png artwork.scimg --mode 6 --fit contain --matte 180018
```

The resize choices are:

- `fit` (default): fill the mode's dimensions and crop excess edges.
- `contain`: preserve the whole image and pad unused area with the matte color.
- `stretch`: fill the dimensions without preserving aspect ratio.

Dithering defaults to Floyd–Steinberg. Use `--dither none` for clean flat-color artwork.

## Sprite atlases and animation frames (Mode 2/3)

A transparent sprite sheet can be sliced into a regular grid of animation-frame cells. Each cell must have a width and height that are multiples of 8 (8–256 pixels). Fully transparent pixels remain sprite color index 0. Visible colors are quantized to the selected SCS master palette: one visible color in Mode 2 or up to three in Mode 3. Identical 8×8 patterns are deduplicated across all frames.

```sh
python3 scsimg.py sprites cordelia-atlas.png cordelia-frames.json \
    --mode 3 --cell 32x32 --tile-base 0x180 --preview cordelia-atlas-preview.png
```

The command writes four assets by default:

- `cordelia-frames.json`: `SCSSPR1` manifest. Each frame records its cell, opaque bounds, and 8×8 hardware-sprite entries. Each entry has `x` and `y` offsets relative to the frame origin and a shared 10-bit `tile_id`.
- `cordelia-frames.vram`: pattern bytes for tile IDs `$000–$0FF` (4 KiB in Mode 3, 2 KiB in Mode 2). This is only the pattern area, not a complete VRAM image.
- `cordelia-frames.chr`: one 16 KiB CHR page for tile IDs `$100–$3FF`, with unused patterns zero-filled.
- `cordelia-frames.pal`: the visible-color master-palette indexes for sprite palette 0 (three bytes in Mode 3, one in Mode 2).

Use `--vram-out`, `--chr-out` and `--palette-out` to choose other paths. `--tile-base` accepts decimal or `0x`-prefixed hexadecimal IDs and lets the atlas occupy a chosen region of the **shared** background/sprite character set. Choose it so it does not overwrite patterns already used by the background. The exported CHR file is a complete single page; combining graphics from multiple sources into the same page requires assigning non-overlapping tile IDs and merging their page data before cartridge packaging. `scsbuild.py --chr` appends CHR pages to the cartridge, while `$3FD5` selects which page is visible.

Every frame is limited to 400 sprite entries and no more than 16 of its own 8×8 entries in one tile row. At runtime, the 16-per-scanline limit applies to **all** active sprites together, including sprites from other objects. The manifest does not position sprites on screen; game code adds the frame's origin to each entry offset, writes the sprite records, and selects the required palette. This command handles regular grid-aligned atlases; it does not infer arbitrary frame boundaries from unstructured artwork.

## Modes supported

| Mode | Graphics layout | Logical dimensions | Converter output |
|---|---|---:|---|
| `$02` | 1-bpp 8×8 tile/background map | 256×200 | 8 KiB VRAM image + optional 16 KiB CHR bank |
| `$03` | 2-bpp 8×8 tile/background map | 256×200 | 8 KiB VRAM image + optional 16 KiB CHR bank |
| `$04–$07` | Bitmap | 128×100 | 1/2/4/8 bpp |
| `$08–$0B` | Bitmap | 128×200 | 1/2/4/8 bpp |
| `$0C–$0F` | Bitmap | 256×200 | 1/2/4/8 bpp |
| `$10` | MIM | 256×200 | 10-bit pixel instructions |
| `$11` | MIM | 256×100 | 10-bit pixel instructions |
| `$12` | MIM | 128×200 | 10-bit pixel instructions |
| `$13` | MIM | 128×100 | 10-bit pixel instructions |

Text modes `$00` and `$01` are not image modes and are not converted by this utility. They are intended for character cells with foreground/background attributes.

## Raw VRAM payloads for assembly projects

`.scimg` is a developer-side asset container; the SCS CPU does not load `.scimg` files directly. Use `--raw` to extract only the bytes which software copies into VRAM:

```sh
python3 scsimg.py convert logo-color.png logo-mode6.bin --mode 6 --raw
```

For low-depth bitmap modes, the converter also writes `logo-mode6.pal`. These bytes are master-palette indices for the SVS `$3FF0–$3FFF` bitmap palette registers, in pixel-index order. Write them before drawing the bitmap. For 8-bpp modes there is no separate palette table because each pixel is already a master-palette index. Modes `$02/$03` output a complete 8 KiB VRAM image, including the first 256 patterns, tile map and background palette data. If the image uses more than 256 unique patterns, the converter also embeds one 16 KiB CHR bank in the `.scimg` asset. With `--raw`, that bank is written alongside the VRAM image as a `.chr` file by default; `--chr-out path.chr` chooses another location. The tile map contains the full 10-bit IDs, so load the companion CHR bank into the cartridge with `scsbuild.py --chr path.chr`. MIM modes output the packed 10-bit instruction stream.

A typical assembly asset declaration is:

```asm
image_palette:
    .incbin "logo-mode6.pal"
image_data:
    .incbin "logo-mode6.bin"
```

The declarations embed bytes in the cartridge ROM; the game must copy the palette and image data to the appropriate SVS registers/VRAM before displaying them. See `examples/image_mode6.asm` for a complete working Mode 6 program: it loads 16 palette entries, copies all 6,400 packed pixels, and fits in an 8 KiB mapperless cartridge with 8 KiB VRAM. Build it with `python3 scsbuild.py asm examples/image_mode6.asm --rom-size 8 -o examples/image_mode6.scs`. See `docs/ASSEMBLY.md` for VRAM banking and CHR-ROM access. Larger assets should normally be stored in CHR ROM or a mapped PRG bank rather than in a tiny mapperless program ROM.

Inspect, extract or render an asset later:

```sh
python3 scsimg.py info logo-mode6.scimg
python3 scsimg.py extract logo-mode6.scimg logo-mode6.bin
python3 scsimg.py preview logo-mode6.scimg logo-preview.png
```

## `.scimg` container format, versions 1 and 2

The container is little-endian and protected with CRC-32. It is not the `.scs` executable cartridge format. Version 1 remains supported; version 2 is used when a tile asset embeds an extended CHR bank.

| Offset | Size | Field |
|---:|---:|---|
| 0 | 4 | ASCII `SCIM` magic |
| 4 | 1 | Version (`1` for legacy assets; `2` when an extended tile CHR bank is embedded) |
| 5 | 1 | SVS mode number (hex `$02–$13`, excluding no modes in that range) |
| 6 | 1 | Bits per pixel (1, 2, 4, 8 or 10) |
| 7 | 1 | Number of following master-palette-index bytes (0–16) |
| 8 | 2 | Logical width |
| 10 | 2 | Logical height |
| 12 | 4 | Payload length |
| 16 | 4 | CRC-32 of the payload |
| 20 | variable | Palette indices, then graphics data |

For indexed bitmap modes with 1/2/4 bpp, the payload begins with 2/4/16 master-palette indices followed by packed pixel data. For 8-bpp modes, there is no palette prefix and pixel bytes are master-palette indices. For MIM, there is no palette prefix; pixels are 10-bit instructions packed four pixels into five bytes, MSB first. For tile modes 2/3, the payload begins with a complete 8192-byte bank-0 VRAM image using the SVS pattern/map/palette layout. Version 2 appends one 16 KiB CHR bank for logical tile IDs `$100–$3FF`; the first 256 patterns remain writable VRAM patterns.

## Quality and hardware limitations

- Low-depth bitmap conversion chooses at most 2, 4 or 16 entries from the supplied SCS master palette. Dithering may improve photographs; `--dither none` is usually cleaner for logos and pixel art.
- 8-bpp conversion can select any of the 256 master palette entries.
- Tile modes expose 1,024 shared logical character IDs and eight background palettes. IDs `$000–$0FF` use VRAM pattern RAM; IDs `$100–$3FF` use the selected 16 KiB CHR page. The converter clusters local tile colors into those eight palettes. If more than 1,024 different patterns are needed, excess patterns are approximated by the closest available pattern; the command reports how many tiles were remapped. A 256×200 screen uses 800 background placements, so one still-screen conversion can require at most 800 unique tile patterns.
- MIM conversion is a greedy stateful encoder. Each pixel may directly load a master color or alter one of the prior pixel's luma, phase or saturation components. The current MIM model is provisional, and the encoder previews the software model rather than calibrated analog composite output. The physical saturation knob affects the result, so the `--outer` assumption matters.
- The `sprites` command extracts grid-aligned transparent sprite atlases and animation frames. It does not automatically segment arbitrary, unstructured artwork. The ordinary `convert` command still produces a full-screen background tilemap and leaves the 400 sprite entries empty.
