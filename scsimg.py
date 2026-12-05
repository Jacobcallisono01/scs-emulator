#!/usr/bin/env python3
"""SCS image converter: PNG/JPEG/BMP -> .scimg assets for SVS modes 2-3, 4-F, 10-13.

Requires Pillow. .scimg is a host-side asset container; it is not a cartridge image.
"""
from __future__ import annotations
import argparse
import collections
import functools
import itertools
import json
import math
import os
import struct
import sys
import zlib
from pathlib import Path
from typing import Optional

from PIL import Image, ImageOps

MAGIC = b"SCIM"
VERSION = 2
HEADER = struct.Struct("<4sBBBBHHII")
PALETTE_BYTES = 768
DEFAULT_OUTER = 0.82


def parse_mode(value: str) -> int:
    s = value.strip().lower().replace("$", "").replace("0x", "")
    if not s:
        raise argparse.ArgumentTypeError("empty mode")
    try:
        m = int(s, 16)
    except ValueError as exc:
        raise argparse.ArgumentTypeError("mode must be hexadecimal (for example 6, C, 10, or 13)") from exc
    if not (2 <= m <= 3 or 4 <= m <= 15 or 16 <= m <= 19):
        raise argparse.ArgumentTypeError("image conversion supports SVS modes 2-3, 4-F and 10-13; text modes 0-1 are not bitmap image modes")
    return m


def geometry(mode: int) -> tuple[int, int, int]:
    if mode in (2, 3):
        return 256, 200, 1 if mode == 2 else 2
    if mode >= 16:
        return (256 if mode < 18 else 128), (100 if mode & 1 else 200), 10
    w = 256 if mode >= 12 else 128
    h = 100 if mode < 8 else 200
    return w, h, 1 << (mode & 3)


def load_master_palette(path: Optional[Path] = None) -> list[tuple[int, int, int]]:
    if path is None:
        path = Path(__file__).with_name("SCS-master-palette.rgb")
    raw = path.read_bytes()
    if len(raw) != PALETTE_BYTES:
        raise ValueError(f"master palette must be exactly {PALETTE_BYTES} bytes (256 RGB triples); got {len(raw)}")
    return [tuple(raw[i:i+3]) for i in range(0, len(raw), 3)]


def make_palette_image(palette: list[tuple[int, int, int]]) -> Image.Image:
    im = Image.new("P", (1, 1))
    im.putpalette([c for rgb in palette for c in rgb])
    return im


def flatten_image(path: Path, matte: tuple[int, int, int]) -> Image.Image:
    try:
        im = Image.open(path)
        im.load()
    except Exception as exc:
        raise ValueError(f"cannot open input image {path}: {exc}") from exc
    rgba = im.convert("RGBA")
    bg = Image.new("RGBA", rgba.size, (*matte, 255))
    return Image.alpha_composite(bg, rgba).convert("RGB")


def fit_image(im: Image.Image, size: tuple[int, int], fit: str, matte: tuple[int, int, int]) -> Image.Image:
    if fit == "stretch":
        return im.resize(size, Image.Resampling.LANCZOS)
    if fit == "contain":
        fitted = ImageOps.contain(im, size, Image.Resampling.LANCZOS)
        canvas = Image.new("RGB", size, matte)
        canvas.paste(fitted, ((size[0]-fitted.width)//2, (size[1]-fitted.height)//2))
        return canvas
    return ImageOps.fit(im, size, method=Image.Resampling.LANCZOS, centering=(0.5, 0.5), bleed=0)


def nearest_master(rgb: tuple[int, int, int], palette: list[tuple[int, int, int]]) -> int:
    r, g, b = rgb
    best_i = 0
    best_d = 1 << 62
    for i, (pr, pg, pb) in enumerate(palette):
        dr, dg, db = r-pr, g-pg, b-pb
        # Mild perceptual weighting: green contributes most to apparent brightness.
        d = 3*dr*dr + 6*dg*dg + 2*db*db
        if d < best_d:
            best_i, best_d = i, d
    return best_i


def quantize_to_master(im: Image.Image, palette: list[tuple[int, int, int]], dither: bool) -> bytes:
    palimg = make_palette_image(palette)
    q = im.quantize(palette=palimg, dither=Image.Dither.FLOYDSTEINBERG if dither else Image.Dither.NONE)
    return q.tobytes()


def quantize_limited(im: Image.Image, palette: list[tuple[int, int, int]], colors: int, dither: bool) -> tuple[list[int], bytes]:
    q = im.quantize(colors=colors, method=Image.Quantize.MEDIANCUT,
                    dither=Image.Dither.FLOYDSTEINBERG if dither else Image.Dither.NONE)
    qdata = q.tobytes()
    qpal = list(q.getpalette("RGB") or [])
    qpal.extend([0] * (768 - len(qpal)))
    master_for_q = []
    for i in range(256):
        rgb = tuple(qpal[i*3:i*3+3])
        master_for_q.append(nearest_master(rgb, palette))
    used = sorted(set(qdata))
    master_codes: list[int] = []
    slot_for_master: dict[int, int] = {}
    q_to_slot = [0] * 256
    for qi in used:
        mi = master_for_q[qi]
        if mi not in slot_for_master:
            slot_for_master[mi] = len(master_codes)
            master_codes.append(mi)
        q_to_slot[qi] = slot_for_master[mi]
    return master_codes, bytes(q_to_slot[i] for i in qdata)


def pack_pixels(indices: bytes, width: int, height: int, bits: int) -> bytes:
    if bits == 8:
        return bytes(indices)
    per_byte = 8 // bits
    mask = (1 << bits) - 1
    out = bytearray((width * height * bits + 7) // 8)
    for i, val in enumerate(indices):
        if val & ~mask:
            raise ValueError(f"pixel index {val} does not fit in {bits} bpp")
        out[i // per_byte] |= (val & mask) << (8 - bits - (i % per_byte) * bits)
    return bytes(out)


def unpack_pixels(data: bytes, width: int, height: int, bits: int) -> bytes:
    if bits == 8:
        return data[:width*height]
    per_byte = 8 // bits
    mask = (1 << bits) - 1
    out = bytearray(width * height)
    for i in range(width * height):
        out[i] = (data[i // per_byte] >> (8 - bits - (i % per_byte) * bits)) & mask
    return bytes(out)


def rgb_dist(a: tuple[int, int, int], b: tuple[int, int, int]) -> int:
    dr, dg, db = a[0]-b[0], a[1]-b[1], a[2]-b[2]
    return 3*dr*dr + 6*dg*dg + 2*db*db


def tile_pattern(values: list[int], bits: int) -> bytes:
    out = bytearray()
    for y in range(8):
        if bits == 1:
            v = 0
            for x in range(8):
                v |= (values[y*8+x] & 1) << (7-x)
            out.append(v)
        else:
            lo = hi = 0
            for x in range(8):
                px = values[y*8+x]
                lo |= (px & 1) << (7-x)
                hi |= ((px >> 1) & 1) << (7-x)
            out.extend((lo, hi))
    return bytes(out)


def tile_hamming(a: bytes, b: bytes, bits: int) -> int:
    if bits == 1:
        return sum((x ^ y).bit_count() for x, y in zip(a, b))
    return sum(sum(((x >> (6-2*k)) & 3) != ((y >> (6-2*k)) & 3) for k in range(4)) for x, y in zip(a, b))


def convert_tile_mode(im: Image.Image, mode: int, palette: list[tuple[int, int, int]], dither: bool, backdrop: Optional[int]) -> tuple[bytes, Image.Image, dict]:
    bits = 1 if mode == 2 else 2
    width, height = 256, 200
    indices = quantize_to_master(im, palette, dither)
    hist = collections.Counter(indices)
    bg = int(backdrop) if backdrop is not None else hist.most_common(1)[0][0]
    if not 0 <= bg <= 255:
        raise ValueError("--backdrop must be a master palette index from 0 to 255")
    freq = [idx for idx, _ in hist.most_common() if idx != bg]
    if not freq:
        freq = [0 if bg != 0 else 224]
    dist = [[rgb_dist(palette[a], palette[b]) for b in range(256)] for a in range(256)]
    if bits == 1:
        # Eight one-foreground-color palettes. Select medoids from all non-background
        # colors so infrequent colors are not lost solely due to global frequency.
        colors = freq[:]
        medoids = [colors[0]]
        while len(medoids) < 8 and len(medoids) < len(colors):
            nxt = max((c for c in colors if c not in medoids), key=lambda c: min(dist[c][m] for m in medoids))
            medoids.append(nxt)
        while len(medoids) < 8: medoids.append(medoids[-1])
        groups = [[c,c,c] for c in medoids]
    else:
        # Determine the three most useful non-background colors in each 8x8 tile,
        # then cluster those local palettes into the SVS's eight hardware palettes.
        local_sets = []
        for ty in range(25):
            for tx in range(32):
                tile = [indices[(ty*8+y)*width+tx*8+x] for y in range(8) for x in range(8)]
                local = [c for c, _ in collections.Counter(c for c in tile if c != bg).most_common(3)]
                while len(local) < 3:
                    local.append(local[-1] if local else freq[0])
                local_sets.append(tuple(sorted(local[:3])))
        counts = collections.Counter(local_sets)
        unique = list(counts)
        perms = tuple(itertools.permutations(range(3)))
        @functools.lru_cache(maxsize=200000)
        def pdist(a, b):
            return min(sum(dist[a[i]][b[p[i]]] for i in range(3)) for p in perms)
        # Farthest-first initialization, weighted tie-breaking by frequency.
        medoids = [max(unique, key=lambda a: counts[a])]
        while len(medoids) < min(8, len(unique)):
            remaining = [u for u in unique if u not in medoids]
            medoids.append(max(remaining, key=lambda u: (min(pdist(u,m) for m in medoids), counts[u])))
        while len(medoids) < 8: medoids.append(medoids[-1])
        # A few weighted k-medoids iterations keep each set of three colors coherent.
        for _ in range(3):
            clusters = [[] for _ in medoids]
            for u in unique:
                gi = min(range(8), key=lambda j: pdist(u, medoids[j]))
                clusters[gi].append(u)
            updated = []
            for gi, cluster in enumerate(clusters):
                if not cluster:
                    updated.append(medoids[gi]); continue
                updated.append(min(cluster, key=lambda a: sum(counts[b]*pdist(a,b) for b in cluster)))
            medoids = updated
        groups = [list(m) for m in medoids]
    vram = bytearray(8192)
    pattern_to_id: dict[bytes, int] = {}
    patterns: list[bytes] = []
    map_reduced = 0
    tile_idx = 0
    for ty in range(25):
        for tx in range(32):
            tile = [indices[(ty*8+y)*width+tx*8+x] for y in range(8) for x in range(8)]
            best_group = 0
            best_cost = None
            for gi, group in enumerate(groups):
                colors = [bg, group[0]] if bits == 1 else [bg, *group]
                cost = sum(min(dist[pix][c] for c in colors) for pix in tile)
                if best_cost is None or cost < best_cost:
                    best_group, best_cost = gi, cost
            group = groups[best_group]
            colors = [bg, group[0]] if bits == 1 else [bg, *group]
            local = []
            for pix in tile:
                best_px = min(range(len(colors)), key=lambda k: dist[pix][colors[k]])
                local.append(best_px)
            pat = tile_pattern(local, bits)
            pid = pattern_to_id.get(pat)
            if pid is None:
                if len(patterns) < 1024:
                    pid = len(patterns)
                    patterns.append(pat)
                    pattern_to_id[pat] = pid
                else:
                    map_reduced += 1
                    best_pid = 0
                    best_h = 1 << 30
                    for cand_id, cand in enumerate(patterns):
                        h = tile_hamming(pat, cand, bits)
                        if h < best_h:
                            best_pid, best_h = cand_id, h
                            if h == 0:
                                break
                    pid = best_pid
            ent = 0x1000 + 2*tile_idx
            vram[ent] = pid & 0xFF
            vram[ent+1] = (best_group & 7) | (((pid >> 8) & 3) << 3)
            tile_idx += 1
    tile_size = 8 if bits == 1 else 16
    chr_data = bytearray(16384)
    for i, pat in enumerate(patterns):
        if i < 256:
            start = i*tile_size
            vram[start:start+tile_size] = pat
        else:
            start = (i-256)*tile_size
            chr_data[start:start+tile_size] = pat
    vram[0x1e40] = bg
    for gi, group in enumerate(groups):
        vram[0x1e41+gi*3:0x1e44+gi*3] = bytes(group[:3])
    # Fill empty background map rows (25-31) with blank tile zero / palette zero.
    for i in range(32*25, 32*32):
        vram[0x1000+2*i] = 0
        vram[0x1001+2*i] = 0
    chr_payload = bytes(chr_data) if len(patterns) > 256 else b""
    preview = render_tile_preview(bytes(vram), bits, palette, chr_payload)
    return bytes(vram), preview, {"backdrop": bg, "patterns": len(patterns), "tiles_remapped": map_reduced, "_chr_data": chr_payload}


def render_tile_preview(vram: bytes, bits: int, palette: list[tuple[int, int, int]], chr_data: bytes = b"") -> Image.Image:
    out = Image.new("RGB", (256, 200))
    pix = out.load()
    for ty in range(25):
        for tx in range(32):
            ent = 0x1000 + 2*(ty*32+tx)
            tile_id = vram[ent] | ((vram[ent+1] & 0x18) << 5)
            pal_id = vram[ent+1] & 7
            pal = [vram[0x1e40]] + list(vram[0x1e41+pal_id*3:0x1e44+pal_id*3])
            tile_size = 8 if bits == 1 else 16
            if tile_id < 256:
                pat = vram[tile_id*tile_size:(tile_id+1)*tile_size]
            else:
                start = (tile_id-256)*tile_size
                pat = chr_data[start:start+tile_size]
                if len(pat) < tile_size:
                    pat = bytes(tile_size)
            for y in range(8):
                for x in range(8):
                    if bits == 1:
                        px = (pat[y] >> (7-x)) & 1
                    else:
                        px = ((pat[y*2] >> (7-x)) & 1) | (((pat[y*2+1] >> (7-x)) & 1) << 1)
                    pix[tx*8+x, ty*8+y] = palette[pal[px]]
    return out


def rgb_to_mim_target(rgb: tuple[int, int, int], outer: float) -> tuple[int, int, int]:
    r, g, b = (v/255.0 for v in rgb)
    y = 0.29893602*r + 0.58704307*g + 0.11402090*b
    i = 0.59594574*r - 0.27438864*g - 0.32155711*b
    q = 0.21149734*r - 0.52291069*g + 0.31141335*b
    phase = (math.atan2(q, i) % (2*math.pi)) * 32 / (2*math.pi)
    sat = math.hypot(i, q) / max(outer, 1e-6) * 31
    return max(0, min(63, int(math.floor(y*63 + 0.5)))), int(math.floor(phase + 0.5)) & 31, max(0, min(31, int(math.floor(sat + 0.5))))


def mim_rgb(l: int, phase: int, sat: int, outer: float) -> tuple[int, int, int]:
    y = l/63.0
    angle = phase*2*math.pi/32
    chroma = sat/31.0*outer
    i, q = math.cos(angle)*chroma, math.sin(angle)*chroma
    def c(v: float) -> int:
        return max(0, min(255, int(v*255 + 0.5)))
    return (c(y+.956*i+.621*q), c(y-.272*i-.647*q), c(y-1.106*i+1.703*q))


def master_state(index: int) -> tuple[int, int, int]:
    y = (index >> 5) & 7
    ch = index & 31
    l = (y*63+3)//7
    if ch == 0:
        return l, 0, 0
    if ch < 16:
        ph = int(math.floor((ch-1)*32.0/15.0 + 0.5)) & 31
        return l, ph, 16
    ph = int(math.floor((ch-16)*32.0/16.0 + 0.5)) & 31
    return l, ph, 31


def pack_10bit(codes: list[int]) -> bytes:
    if len(codes) % 4:
        raise ValueError("MIM pixel count must be divisible by four")
    out = bytearray()
    for i in range(0, len(codes), 4):
        a, b, c, d = codes[i:i+4]
        out.extend((a >> 2, ((a & 3) << 6) | (b >> 4), ((b & 15) << 4) | (c >> 6), ((c & 63) << 2) | (d >> 8), d & 255))
    return bytes(out)


def unpack_10bit(data: bytes) -> list[int]:
    if len(data) % 5:
        raise ValueError("MIM data length must be divisible by five")
    out = []
    for i in range(0, len(data), 5):
        a, b, c, d, e = data[i:i+5]
        out.extend(((a<<2)|(b>>6), ((b&63)<<4)|(c>>4), ((c&15)<<6)|(d>>2), ((d&3)<<8)|e))
    return out


def mim_preview(codes: list[int], width: int, height: int, outer: float, master: list[tuple[int, int, int]]) -> Image.Image:
    out = Image.new("RGB", (width, height))
    p = out.load()
    pos = 0
    for y in range(height):
        l = phase = sat = 0
        for x in range(width):
            q = codes[pos]; pos += 1
            op, data = q >> 8, q & 255
            if op == 0:
                l, phase, sat = master_state(data)
                col = master[data]
            elif op == 1:
                l = data & 63; col = mim_rgb(l, phase, sat, outer)
            elif op == 2:
                phase = data & 31; col = mim_rgb(l, phase, sat, outer)
            else:
                sat = data & 31; col = mim_rgb(l, phase, sat, outer)
            p[x, y] = col
    return out


def convert_mim(im: Image.Image, mode: int, palette: list[tuple[int, int, int]], outer: float) -> tuple[bytes, Image.Image, dict]:
    width, height, _ = geometry(mode)
    # Closest master color is a competing one-pixel operation in addition to state edits.
    direct = quantize_to_master(im, palette, False)
    # Do not use Image.get_flattened_data(): it is only available in newer
    # Pillow releases. PixelAccess has been stable for much longer and also
    # avoids allocating a second full-frame list of RGB tuples.
    source_pixels = im.load()
    direct_rgb = [palette[i] for i in range(256)]
    out_codes: list[int] = []
    preview = Image.new("RGB", (width, height))
    pix = preview.load()
    direct_count = 0
    for y in range(height):
        l = phase = sat = 0
        row = y*width
        for x in range(width):
            idx = row+x
            target = source_pixels[x, y]
            tl, tp, ts = rgb_to_mim_target(target, outer)
            candidates = []
            # Operation 1: set luminance only.
            c1 = mim_rgb(tl, phase, sat, outer)
            candidates.append((rgb_dist(target, c1), 1, tl, (tl, phase, sat), c1))
            # Operation 2: set chroma phase only.
            c2 = mim_rgb(l, tp, sat, outer)
            candidates.append((rgb_dist(target, c2), 2, tp, (l, tp, sat), c2))
            # Operation 3: set chroma saturation only.
            c3 = mim_rgb(l, phase, ts, outer)
            candidates.append((rgb_dist(target, c3), 3, ts, (l, phase, ts), c3))
            # Operation 0: load an exact one of the 256 master colors and re-seed state.
            di = direct[idx]
            dl, dp, ds = master_state(di)
            c0 = direct_rgb[di]
            candidates.append((rgb_dist(target, c0), 0, di, (dl, dp, ds), c0))
            err, op, data, state, col = min(candidates, key=lambda t: t[0])
            out_codes.append((op << 8) | data)
            l, phase, sat = state
            pix[x, y] = col
            if op == 0:
                direct_count += 1
    packed = pack_10bit(out_codes)
    return packed, preview, {"direct_loads": direct_count, "outer_assumption": outer}


def build_asset(mode: int, width: int, height: int, bits: int, palette_codes: bytes, data: bytes, chr_data: bytes = b"") -> bytes:
    payload = palette_codes + data + chr_data
    crc = zlib.crc32(payload) & 0xffffffff
    version = 2 if chr_data else 1
    return HEADER.pack(MAGIC, version, mode, bits, len(palette_codes), width, height, len(payload), crc) + payload


def parse_asset(blob: bytes) -> tuple[dict, bytes, bytes]:
    if len(blob) < HEADER.size:
        raise ValueError("truncated SCIM asset header")
    magic, version, mode, bits, pcount, width, height, plen, crc = HEADER.unpack_from(blob)
    if magic != MAGIC or version not in (1, 2):
        raise ValueError("unsupported SCIM asset or version")
    payload = blob[HEADER.size:]
    if len(payload) != plen or zlib.crc32(payload) & 0xffffffff != crc:
        raise ValueError("SCIM payload length or CRC mismatch")
    if pcount > 16 or pcount > len(payload):
        raise ValueError("invalid SCIM palette length")
    palette_data, raw_data = payload[:pcount], payload[pcount:]
    expected = {2:8192, 3:8192}.get(mode)
    if expected is None:
        _, _, b = geometry(mode)
        expected = width*height*b//8
    if len(raw_data) < expected:
        raise ValueError(f"invalid image payload length: expected at least {expected}, got {len(raw_data)}")
    data, chr_data = raw_data[:expected], raw_data[expected:]
    if mode in (2, 3):
        if version == 1 and chr_data:
            raise ValueError("version 1 tile assets cannot contain CHR data")
        if chr_data and (version != 2 or len(chr_data) != 16384):
            raise ValueError("extended tile assets require one 16 KiB CHR bank")
    elif chr_data:
        raise ValueError("CHR extension data is only valid for tile modes 2 and 3")
    info = {"mode":mode,"width":width,"height":height,"bpp":bits,"palette_count":pcount,"data_length":len(data),"payload_length":len(payload),"chr_data_length":len(chr_data),"asset_version":version}
    if chr_data:
        info["_chr_data"] = chr_data
    return info, palette_data, data


def render_asset(info: dict, palette_data: bytes, data: bytes, master: list[tuple[int, int, int]], outer: float) -> Image.Image:
    mode, width, height, bits = info["mode"], info["width"], info["height"], info["bpp"]
    if mode in (2,3):
        return render_tile_preview(data, bits, master, info.get("_chr_data", b""))
    if mode >= 16:
        return mim_preview(unpack_10bit(data), width, height, outer, master)
    indices = unpack_pixels(data, width, height, bits)
    if bits == 8:
        colors = master
    else:
        colors = [master[i] for i in palette_data]
        if not colors:
            raise ValueError("low-depth bitmap asset is missing its palette")
    out = Image.new("RGB", (width, height))
    out.putdata([colors[i] if i < len(colors) else (255,0,255) for i in indices])
    return out


def convert_image(input_path: Path, mode: int, palette_path: Optional[Path] = None, fit: str = "fit", dither: bool = True,
                  matte: tuple[int,int,int] = (0,0,0), backdrop: Optional[int] = None, outer: float = DEFAULT_OUTER) -> tuple[bytes, Image.Image, dict]:
    master = load_master_palette(palette_path)
    width, height, bits = geometry(mode)
    im = fit_image(flatten_image(input_path, matte), (width, height), fit, matte)
    if mode in (2,3):
        data, preview, meta = convert_tile_mode(im, mode, master, dither, backdrop)
        asset = build_asset(mode, width, height, bits, b"", data, meta.get("_chr_data", b""))
        return asset, preview, meta
    if mode >= 16:
        data, preview, meta = convert_mim(im, mode, master, outer)
        return build_asset(mode, width, height, bits, b"", data), preview, meta
    if bits == 8:
        codes = quantize_to_master(im, master, dither)
        data = bytes(codes)
        preview = Image.new("RGB", (width,height))
        preview.putdata([master[i] for i in data])
        return build_asset(mode,width,height,bits,b"",data),preview,{"colors_used":len(set(data))}
    palette_codes, indices = quantize_limited(im, master, 1<<bits, dither)
    data = pack_pixels(indices, width, height, bits)
    # Hardware palette table has exactly 2^bpp meaningful entries; unused slots are zeroed.
    pbytes = bytes((palette_codes + [0]*(1<<bits))[:1<<bits])
    preview = Image.new("RGB", (width,height))
    colors = [master[i] for i in pbytes]
    preview.putdata([colors[i] for i in indices])
    return build_asset(mode,width,height,bits,pbytes,data),preview,{"palette_codes":list(pbytes),"colors_used":len(set(indices))}


def write_raw(asset: bytes, output: Path, palette_out: Optional[Path], chr_out: Optional[Path] = None) -> None:
    info, pal, data = parse_asset(asset)
    if palette_out and not pal:
        raise ValueError("--palette-out is only valid for low-depth bitmap modes 4-6, 8-A, C-E")
    output.write_bytes(data)
    if pal:
        pp = palette_out or output.with_suffix(".pal")
        pp.write_bytes(pal)
        print(f"Palette indices: {pp} ({len(pal)} master-color entries)")
    chr_data = info.get("_chr_data", b"")
    if chr_data:
        cp = chr_out or output.with_suffix(".chr")
        cp.write_bytes(chr_data)
        print(f"CHR bank: {cp} ({len(chr_data)} bytes)")
    elif chr_out:
        raise ValueError("--chr-out was supplied, but this asset uses no extended CHR tiles")




def parse_cell_size(value: str) -> tuple[int, int]:
    try:
        parts=value.lower().replace("×","x").split("x",1)
        if len(parts)!=2: raise ValueError
        w,h=(int(x.strip(),0) for x in parts)
        if not (8<=w<=256 and 8<=h<=256 and w%8==0 and h%8==0): raise ValueError
        return w,h
    except ValueError as exc:
        raise argparse.ArgumentTypeError("cell size must be WIDTHxHEIGHT, multiples of 8 from 8 to 256 (for example 32x32)") from exc

def parse_tile_base(value: str) -> int:
    try:
        v=int(value.strip().replace("$","0x"),0)
        if not 0<=v<1024: raise ValueError
        return v
    except ValueError as exc:
        raise argparse.ArgumentTypeError("tile base must be from 0 to 1023 (decimal or 0x-prefixed hex)") from exc

def convert_sprite_atlas(input_path: Path, mode: int, cell: tuple[int,int], palette_path: Optional[Path], tile_base: int):
    """Convert a transparent grid of animation frames to shared 8x8 sprite patterns."""
    if mode not in (2,3):
        raise ValueError("sprite atlases support Mode 2 (1bpp) and Mode 3 (2bpp) only")
    try:
        source=Image.open(input_path).convert("RGBA")
        source.load()
    except Exception as exc:
        raise ValueError(f"cannot open sprite atlas {input_path}: {exc}") from exc
    cw,ch=cell
    if source.width%cw or source.height%ch:
        raise ValueError(f"atlas dimensions {source.width}x{source.height} must be exact multiples of the {cw}x{ch} frame cell")
    master=load_master_palette(palette_path)
    bits=1 if mode==2 else 2
    color_count=1 if bits==1 else 3
    source_pixels=source.load()
    opaque=[]
    for sy in range(source.height):
        for sx in range(source.width):
            rgba=source_pixels[sx,sy]
            if rgba[3]>=128: opaque.append(rgba[:3])
    if not opaque:
        raise ValueError("sprite atlas contains no opaque pixels")
    sample=Image.new("RGB",(len(opaque),1));sample.putdata(opaque)
    selected,_=quantize_limited(sample,master,color_count,False)
    selected=selected[:color_count]
    if not selected: selected=[nearest_master(opaque[0],master)]
    while len(selected)<color_count: selected.append(selected[-1])
    palette_rgb=[master[i] for i in selected]

    # Transparent pixels map to sprite color zero; visible pixels map to 1..3.
    index_image=Image.new("L",source.size,0)
    srcpx=source.load(); outpx=index_image.load()
    for y in range(source.height):
        for x in range(source.width):
            r,g,b,a=srcpx[x,y]
            if a<128: continue
            best=min(range(color_count),key=lambda j:rgb_dist((r,g,b),palette_rgb[j]))
            outpx[x,y]=best+1

    pattern_ids: dict[bytes,int]={}
    patterns: list[bytes]=[]
    frames=[]
    preview=Image.new("RGBA",source.size,(0,0,0,0))
    prv=preview.load();ipx=index_image.load()
    frame_index=0
    for top in range(0,source.height,ch):
        for left in range(0,source.width,cw):
            bbox=index_image.crop((left,top,left+cw,top+ch)).getbbox()
            if bbox is None:
                frames.append({"index":frame_index,"cell":[left,top,cw,ch],"bbox":None,"entries":[],"entry_count":0})
                frame_index+=1;continue
            bx0,by0,bx1,by1=bbox
            bx0=(bx0//8)*8;by0=(by0//8)*8
            bw=((bx1-bx0+7)//8)*8;bh=((by1-by0+7)//8)*8
            if bw>256 or bh>256:
                raise ValueError(f"frame {frame_index} opaque bounds exceed the 256x256 sprite-coordinate area")
            entries=[];row_counts=[]
            for ty in range(0,bh,8):
                row_count=0
                for tx in range(0,bw,8):
                    vals=[];opaque_tile=False
                    for yy in range(8):
                        for xx in range(8):
                            sx=left+bx0+tx+xx;sy=top+by0+ty+yy
                            val=ipx[sx,sy] if sx<left+cw and sy<top+ch else 0
                            vals.append(val);opaque_tile |= val!=0
                    if not opaque_tile: continue
                    pat=tile_pattern(vals,bits)
                    tid=pattern_ids.get(pat)
                    if tid is None:
                        tid=len(patterns);pattern_ids[pat]=tid;patterns.append(pat)
                    entries.append({"x":bx0+tx,"y":by0+ty,"tile_id":tile_base+tid})
                    row_count+=1
                row_counts.append(row_count)
            if len(entries)>400:
                raise ValueError(f"frame {frame_index} needs {len(entries)} hardware sprite entries; the SCS limit is 400")
            if row_counts and max(row_counts)>16:
                raise ValueError(f"frame {frame_index} has {max(row_counts)} sprite tiles on one 8-pixel row; the SCS limit is 16 per scanline")
            for yy in range(by0,min(by0+bh,ch)):
                for xx in range(bx0,min(bx0+bw,cw)):
                    v=ipx[left+xx,top+yy]
                    if v:
                        r,g,b=master[selected[v-1]]
                        prv[left+xx,top+yy]=(r,g,b,255)
            frames.append({"index":frame_index,"cell":[left,top,cw,ch],"bbox":[bx0,by0,bw,bh],"entries":entries,"entry_count":len(entries)})
            frame_index+=1
    if tile_base+len(patterns)>1024:
        raise ValueError(f"sprite atlas needs {len(patterns)} unique patterns at base {tile_base}; only {1024-tile_base} tile IDs remain")

    tile_bytes=8*bits
    vram=bytearray(256*tile_bytes)
    chr_page=bytearray(16384)
    for i,pat in enumerate(patterns):
        tid=tile_base+i
        if tid<256:
            off=tid*tile_bytes;vram[off:off+tile_bytes]=pat
        else:
            off=(tid-256)*tile_bytes;chr_page[off:off+tile_bytes]=pat
    manifest={
        "format":"SCSSPR1","version":1,"mode":mode,"bits_per_pixel":bits,
        "tile_base":tile_base,"tile_count":len(patterns),"tile_bytes":tile_bytes,
        "sprite_palette":selected,"sprite_palette_index":0,
        "vram_pattern_bytes":len(vram),"chr_page_bytes":len(chr_page),
        "frame_cell":[cw,ch],"atlas_size":[source.width,source.height],"frames":frames,
        "notes":["Frame entry x/y values are relative to the frame's top-left origin.",
                 "Each entry describes one 8x8 hardware sprite; tile IDs share the background character set.",
                 "At runtime, keep the total active sprites at 16 per scanline across the entire scene."]
    }
    return manifest,bytes(vram),bytes(chr_page),bytes(selected),preview


def parse_rgb(value: str) -> tuple[int,int,int]:
    s = value.lstrip("#")
    if len(s) != 6:
        raise argparse.ArgumentTypeError("matte color must be RRGGBB, for example 000000")
    try:
        return tuple(int(s[i:i+2],16) for i in (0,2,4))
    except ValueError as exc:
        raise argparse.ArgumentTypeError("matte color must be hexadecimal RRGGBB") from exc


def run_gui(default_palette: Optional[Path] = None) -> int:
    import tkinter as tk
    from tkinter import ttk, filedialog, messagebox
    from PIL import ImageTk
    root = tk.Tk()
    root.title("SCS Image Converter")
    root.minsize(760, 540)
    root.columnconfigure(1, weight=1)
    root.rowconfigure(5, weight=1)
    src = tk.StringVar()
    dst = tk.StringVar()
    modevar = tk.StringVar(value="06 — 128×100 — 4 bpp")
    dvar = tk.BooleanVar(value=True)
    fitvar = tk.StringVar(value="fit")
    status = tk.StringVar(value="Choose an image and an SVS mode.")
    modes = [
        ("02 — 256×200 — 1 bpp tile/sprite", "2"),("03 — 256×200 — 2 bpp tile/sprite", "3"),
        ("04 — 128×100 — 1 bpp", "4"),("05 — 128×100 — 2 bpp", "5"),("06 — 128×100 — 4 bpp", "6"),("07 — 128×100 — 8 bpp", "7"),
        ("08 — 128×200 — 1 bpp", "8"),("09 — 128×200 — 2 bpp", "9"),("0A — 128×200 — 4 bpp", "A"),("0B — 128×200 — 8 bpp", "B"),
        ("0C — 256×200 — 1 bpp", "C"),("0D — 256×200 — 2 bpp", "D"),("0E — 256×200 — 4 bpp", "E"),("0F — 256×200 — 8 bpp", "F"),
        ("10 — 256×200 — MIM", "10"),("11 — 256×100 — MIM", "11"),("12 — 128×200 — MIM", "12"),("13 — 128×100 — MIM", "13")]
    label_to_mode = dict(modes)
    row=0
    tk.Label(root,text="Input image").grid(row=row,column=0,sticky="w",padx=10,pady=7)
    ttk.Entry(root,textvariable=src).grid(row=row,column=1,sticky="ew",padx=5)
    def browse_src():
        p=filedialog.askopenfilename(filetypes=[("Images","*.png *.jpg *.jpeg *.bmp *.gif *.tif *.tiff *.webp"),("All files","*.*")])
        if p:
            src.set(p)
            if not dst.get(): dst.set(str(Path(p).with_suffix(".scimg")))
    ttk.Button(root,text="Browse…",command=browse_src).grid(row=row,column=2,padx=8)
    row+=1
    tk.Label(root,text="Output asset").grid(row=row,column=0,sticky="w",padx=10,pady=7)
    ttk.Entry(root,textvariable=dst).grid(row=row,column=1,sticky="ew",padx=5)
    def browse_dst():
        p=filedialog.asksaveasfilename(defaultextension=".scimg",filetypes=[("SCS image asset","*.scimg"),("All files","*.*")])
        if p: dst.set(p)
    ttk.Button(root,text="Save as…",command=browse_dst).grid(row=row,column=2,padx=8)
    row+=1
    tk.Label(root,text="SVS mode (hex)").grid(row=row,column=0,sticky="w",padx=10,pady=7)
    cb=ttk.Combobox(root,textvariable=modevar,values=[m[0] for m in modes],state="readonly")
    cb.grid(row=row,column=1,sticky="ew",padx=5)
    row+=1
    opts=ttk.Frame(root);opts.grid(row=row,column=0,columnspan=3,sticky="ew",padx=10,pady=5)
    ttk.Checkbutton(opts,text="Floyd–Steinberg dithering",variable=dvar).pack(side="left",padx=(0,20))
    ttk.Label(opts,text="Resize:").pack(side="left")
    ttk.Combobox(opts,textvariable=fitvar,values=["fit","contain","stretch"],state="readonly",width=10).pack(side="left",padx=5)
    row+=1
    preview_label=ttk.Label(root,text="Converted preview appears here",anchor="center")
    preview_label.grid(row=row,column=0,columnspan=3,sticky="nsew",padx=10,pady=8)
    root.rowconfigure(row,weight=1)
    row+=1
    ttk.Label(root,textvariable=status).grid(row=row,column=0,columnspan=3,sticky="w",padx=10,pady=4)
    row+=1
    photo_ref={}
    def do_convert():
        if not src.get() or not Path(src.get()).is_file():
            messagebox.showerror("SCS Image Converter","Choose an existing input image.");return
        if not dst.get():
            messagebox.showerror("SCS Image Converter","Choose an output filename.");return
        try:
            m=parse_mode(label_to_mode[modevar.get()])
            asset,preview,meta=convert_image(Path(src.get()),m,default_palette,fitvar.get(),dvar.get())
            Path(dst.get()).write_bytes(asset)
            thumb=preview.copy();thumb.thumbnail((620,370),Image.Resampling.NEAREST)
            photo_ref["img"]=ImageTk.PhotoImage(thumb)
            preview_label.configure(image=photo_ref["img"],text="")
            shown_meta = {k: v for k, v in meta.items() if not k.startswith("_")}
            status.set(f"Saved {dst.get()} · mode ${m:X} · {len(asset)} bytes · {shown_meta}")
        except Exception as exc:
            messagebox.showerror("Conversion failed",str(exc));status.set("Conversion failed.")
    ttk.Button(root,text="Convert image",command=do_convert).grid(row=row,column=0,columnspan=3,pady=9)
    root.mainloop()
    return 0


def main(argv: Optional[list[str]] = None) -> int:
    argv = list(sys.argv[1:] if argv is None else argv)
    if argv == ["--gui"]:
        return run_gui()
    parser = argparse.ArgumentParser(description="Convert images to native SCS SVS bitmap, tile or MIM assets.")
    sub = parser.add_subparsers(dest="command",required=True)
    conv=sub.add_parser("convert",help="convert an image into a .scimg asset or raw VRAM data")
    conv.add_argument("input",type=Path)
    conv.add_argument("output",type=Path)
    conv.add_argument("--mode",required=True,type=parse_mode,help="hex SVS mode: 2, 3, 4-F, or 10-13")
    conv.add_argument("--palette",type=Path,help="custom 768-byte RGB master palette; defaults to SCS-master-palette.rgb beside this script")
    conv.add_argument("--fit",choices=("fit","contain","stretch"),default="fit",help="fit=crop to fill, contain=letterbox, stretch=distort")
    conv.add_argument("--dither",choices=("floyd","none"),default="floyd")
    conv.add_argument("--matte",type=parse_rgb,default=(0,0,0),help="background for transparent pixels, RRGGBB")
    conv.add_argument("--backdrop",type=lambda s:int(s.lower().replace("$", "").replace("0x", ""),16),help="mode 2/3 shared background master index (hex)")
    conv.add_argument("--outer",type=float,default=DEFAULT_OUTER,help="assumed physical outer saturation knob for MIM conversion (default 0.82)")
    conv.add_argument("--raw",action="store_true",help="write only VRAM payload; also writes a .pal for indexed bitmap modes")
    conv.add_argument("--palette-out",type=Path,help="palette output path when using --raw")
    conv.add_argument("--chr-out",type=Path,help="also write the extended 16 KiB CHR bank as a separate file")
    conv.add_argument("--preview",type=Path,help="also save a PNG preview of the encoded result")
    spr=sub.add_parser("sprites",help="extract 8x8 sprite patterns and animation frames from a transparent grid atlas")
    spr.add_argument("input",type=Path)
    spr.add_argument("output",type=Path,help="JSON sprite manifest output")
    spr.add_argument("--mode",type=parse_mode,choices=(2,3),default=3,help="sprite graphics mode: 2 (1bpp) or 3 (2bpp)")
    spr.add_argument("--cell",required=True,type=parse_cell_size,help="frame-cell size, WIDTHxHEIGHT, e.g. 32x32")
    spr.add_argument("--palette",type=Path,help="custom 768-byte RGB master palette")
    spr.add_argument("--tile-base",type=parse_tile_base,default=0,help="first shared tile ID assigned to atlas patterns; decimal or 0x-prefixed hex")
    spr.add_argument("--vram-out",type=Path,help="output for 256 writable tile patterns")
    spr.add_argument("--chr-out",type=Path,help="output for the 16 KiB extended CHR page")
    spr.add_argument("--palette-out",type=Path,help="output for the sprite palette bytes")
    spr.add_argument("--preview",type=Path,help="save the quantized transparent atlas preview")
    inf=sub.add_parser("info",help="validate and describe a .scimg asset")
    inf.add_argument("asset",type=Path)
    ext=sub.add_parser("extract",help="extract raw VRAM payload from a .scimg asset")
    ext.add_argument("asset",type=Path);ext.add_argument("output",type=Path);ext.add_argument("--palette-out",type=Path);ext.add_argument("--chr-out",type=Path)
    prv=sub.add_parser("preview",help="render a .scimg asset to a PNG preview")
    prv.add_argument("asset",type=Path);prv.add_argument("output",type=Path);prv.add_argument("--outer",type=float,default=DEFAULT_OUTER);prv.add_argument("--palette",type=Path)
    args=parser.parse_args(argv)
    try:
        if args.command=="convert":
            if not (0.0 <= args.outer <= 1.0): raise ValueError("--outer must be between 0 and 1")
            asset,preview,meta=convert_image(args.input,args.mode,args.palette,args.fit,args.dither=="floyd",args.matte,args.backdrop,args.outer)
            info,pal,data=parse_asset(asset)
            if args.raw: write_raw(asset,args.output,args.palette_out,args.chr_out)
            else:
                args.output.write_bytes(asset)
                if args.chr_out:
                    chr_data=info.get("_chr_data",b"")
                    if not chr_data: raise ValueError("--chr-out was supplied, but this asset uses no extended CHR tiles")
                    args.chr_out.write_bytes(chr_data)
            if args.preview: preview.save(args.preview)
            print(f"Converted {args.input} -> {args.output}: mode ${args.mode:X}, {info['width']}x{info['height']}, {info['bpp']} bpp, {info['data_length']} data bytes, {info['chr_data_length']} CHR bytes, {len(asset)} file bytes")
            if meta:
                meta={k:v for k,v in meta.items() if not k.startswith("_")}
                print("Details:",meta)
            return 0
        if args.command=="sprites":
            manifest,vram_data,chr_data,pal_data,preview=convert_sprite_atlas(args.input,args.mode,args.cell,args.palette,args.tile_base)
            args.output.write_text(json.dumps(manifest,indent=2)+"\n",encoding="utf-8")
            vp=args.vram_out or args.output.with_suffix(".vram")
            cp=args.chr_out or args.output.with_suffix(".chr")
            pp=args.palette_out or args.output.with_suffix(".pal")
            vp.write_bytes(vram_data);cp.write_bytes(chr_data);pp.write_bytes(pal_data)
            if args.preview: preview.save(args.preview)
            print(f"Extracted {len(manifest['frames'])} frames, {manifest['tile_count']} unique Mode {args.mode} patterns")
            print(f"Manifest: {args.output}\nVRAM patterns: {vp} ({len(vram_data)} bytes)\nCHR page: {cp} ({len(chr_data)} bytes)\nSprite palette: {pp}")
            return 0
        if args.command=="info":
            info,pal,data=parse_asset(args.asset.read_bytes())
            print(f"SCS image asset v{info['asset_version']}")
            print(f"mode: ${info['mode']:02X} ({info['mode']} decimal)")
            for k,v in info.items():
                if k != "mode" and not k.startswith("_"): print(f"{k}: {v}")
            if pal: print("palette master indices:"," ".join(f"{x:02X}" for x in pal))
            return 0
        if args.command=="extract":
            info,pal,data=parse_asset(args.asset.read_bytes())
            args.output.write_bytes(data)
            chr_data=info.get("_chr_data",b"")
            if chr_data:
                cp=args.chr_out or args.output.with_suffix(".chr")
                cp.write_bytes(chr_data);print(f"CHR bank written to {cp}")
            elif args.chr_out: raise ValueError("--chr-out was supplied, but this asset uses no extended CHR tiles")
            if pal:
                pp=args.palette_out or args.output.with_suffix(".pal")
                pp.write_bytes(pal);print(f"Palette written to {pp}")
            elif args.palette_out: raise ValueError("asset has no separate bitmap palette")
            print(f"Extracted mode ${info['mode']:X} raw data to {args.output}")
            return 0
        if args.command=="preview":
            master=load_master_palette(args.palette)
            info,pal,data=parse_asset(args.asset.read_bytes())
            render_asset(info,pal,data,master,args.outer).save(args.output)
            print(f"Preview saved to {args.output}")
            return 0
    except (OSError,ValueError,struct.error) as exc:
        print(f"scsimg: error: {exc}",file=sys.stderr)
        return 2
    return 1

if __name__=="__main__":
    raise SystemExit(main())
