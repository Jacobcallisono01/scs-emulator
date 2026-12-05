#!/usr/bin/env python3
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import scsimg
from PIL import Image


class SCSImageTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory(prefix="scsimg-test-")
        cls.tmp = Path(cls.temp.name)
        im = Image.new("RGB", (37, 29))
        px = im.load()
        for y in range(im.height):
            for x in range(im.width):
                px[x, y] = ((x*7+y*3) & 255, (x*2+y*11) & 255, (x*13+y*5) & 255)
        cls.image = cls.tmp / "input.png"
        im.save(cls.image)
        cls.palette = scsimg.load_master_palette(ROOT / "SCS-master-palette.rgb")

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def test_bit_packing_roundtrip(self):
        for bits in (1, 2, 4, 8):
            mask = (1 << bits)-1
            values = bytes((i*7) & mask for i in range(128*100))
            packed = scsimg.pack_pixels(values, 128, 100, bits)
            self.assertEqual(scsimg.unpack_pixels(packed,128,100,bits),values)

    def test_mim_10bit_roundtrip(self):
        codes = [(i*73) & 1023 for i in range(400)]
        self.assertEqual(scsimg.unpack_10bit(scsimg.pack_10bit(codes)), codes)

    def test_bitmap_modes(self):
        for mode in (4,5,6,7,8,9,10,11,12,13,14,15):
            with self.subTest(mode=mode):
                asset, preview, meta = scsimg.convert_image(self.image, mode, ROOT / "SCS-master-palette.rgb", "fit", False)
                info, pal, data = scsimg.parse_asset(asset)
                w,h,b = scsimg.geometry(mode)
                self.assertEqual((info["width"],info["height"],info["bpp"]),(w,h,b))
                self.assertEqual(len(data),w*h*b//8)
                self.assertEqual(preview.size,(w,h))
                self.assertTrue(len(pal) in (0,1<<b))

    def test_tile_modes(self):
        for mode in (2,3):
            with self.subTest(mode=mode):
                asset, preview, meta = scsimg.convert_image(self.image, mode, ROOT / "SCS-master-palette.rgb", "fit", False)
                info, pal, data = scsimg.parse_asset(asset)
                self.assertEqual(len(data),8192)
                self.assertEqual((info["width"],info["height"]),(256,200))
                self.assertEqual(preview.size,(256,200))
                self.assertGreaterEqual(meta["patterns"],1)
                self.assertLessEqual(meta["patterns"],1024)

    def test_extended_tile_patterns_use_chr_bank(self):
        import random
        master = self.palette
        image = Image.new("RGB", (256, 200), master[0])
        pixels = image.load()
        rng = random.Random(6502)
        seen = set()
        for tile in range(800):
            pattern = rng.getrandbits(64)
            while pattern in seen:
                pattern = rng.getrandbits(64)
            seen.add(pattern)
            tx, ty = tile % 32, tile // 32
            for y in range(8):
                for x in range(8):
                    pixels[tx*8+x, ty*8+y] = master[224] if (pattern >> (y*8+x)) & 1 else master[0]
        src = self.tmp / "many-tiles.png"
        image.save(src)
        asset, preview, meta = scsimg.convert_image(src, 3, ROOT / "SCS-master-palette.rgb", "stretch", False)
        info, pal, data = scsimg.parse_asset(asset)
        self.assertEqual(info["asset_version"], 2)
        self.assertEqual(info["data_length"], 8192)
        self.assertEqual(info["chr_data_length"], 16384)
        self.assertGreater(meta["patterns"], 256)
        self.assertLessEqual(meta["patterns"], 1024)
        self.assertEqual(len(data), 8192)
        # Map entry 256 has low byte 0 and upper pattern bits in attr bits 3-4.
        entry = 0x1000 + 2*256
        self.assertEqual(data[entry], 0)
        self.assertEqual(data[entry+1] & 0x18, 0x08)
        rebuilt = scsimg.render_asset(info, pal, data, master, 0.82)
        self.assertEqual(preview.tobytes(), rebuilt.tobytes())

    def test_sprite_atlas_extracts_frames_and_shared_patterns(self):
        atlas = Image.new("RGBA", (32, 16), (0, 0, 0, 0))
        px = atlas.load()
        for base_x in (0, 16):
            for y in range(0, 8):
                for x in range(1, 8): px[base_x+x, y] = (255, 80, 160, 255)
                for x in range(8, 16): px[base_x+x, y] = (80, 40, 180, 255)
        src = self.tmp / "sprite-atlas.png"
        atlas.save(src)
        manifest, vram, chr_page, sprite_palette, preview = scsimg.convert_sprite_atlas(
            src, 3, (16, 16), ROOT / "SCS-master-palette.rgb", 255
        )
        self.assertEqual(manifest["format"], "SCSSPR1")
        self.assertEqual(len(manifest["frames"]), 2)
        self.assertEqual(manifest["tile_count"], 2)
        self.assertEqual(manifest["frames"][0]["entry_count"], 2)
        self.assertEqual(manifest["frames"][1]["entry_count"], 2)
        self.assertEqual(
            [x["tile_id"] for x in manifest["frames"][0]["entries"]],
            [x["tile_id"] for x in manifest["frames"][1]["entries"]],
        )
        self.assertEqual(len(vram), 4096)
        self.assertEqual(len(chr_page), 16384)
        self.assertEqual(len(sprite_palette), 3)
        self.assertNotEqual(vram[255*16:256*16], bytes(16))
        self.assertNotEqual(chr_page[:16], bytes(16))
        self.assertEqual(preview.size, (32, 16))

    def test_sprite_atlas_enforces_scanline_entry_limit(self):
        atlas = Image.new("RGBA", (136, 8), (200, 30, 100, 255))
        src = self.tmp / "too-wide-sprite.png"
        atlas.save(src)
        with self.assertRaisesRegex(ValueError, "17 sprite tiles"):
            scsimg.convert_sprite_atlas(src, 3, (136, 8), ROOT / "SCS-master-palette.rgb", 0)

    def test_mim_modes(self):
        for mode in (16,17,18,19):
            with self.subTest(mode=mode):
                asset, preview, meta = scsimg.convert_image(self.image, mode, ROOT / "SCS-master-palette.rgb", "fit", False)
                info, pal, data = scsimg.parse_asset(asset)
                w,h,b = scsimg.geometry(mode)
                self.assertEqual(len(data),w*h*10//8)
                self.assertEqual(preview.size,(w,h))
                self.assertEqual(b,10)

    def test_mim_modes_without_new_pillow_flatten_api(self):
        # Older Pillow releases do not provide Image.get_flattened_data().
        # Make the method unusable even on newer Pillow to prove the MIM
        # converter relies only on the long-supported PixelAccess API.
        original = getattr(Image.Image, "get_flattened_data", None)
        try:
            if original is not None:
                def unsupported(*args, **kwargs):
                    raise AttributeError("Image object has no attribute 'get_flattened_data'")
                Image.Image.get_flattened_data = unsupported
            for mode in (16, 17, 18, 19):
                with self.subTest(mode=mode):
                    asset, preview, meta = scsimg.convert_image(
                        self.image, mode, ROOT / "SCS-master-palette.rgb", "fit", False
                    )
                    info, pal, data = scsimg.parse_asset(asset)
                    w, h, _ = scsimg.geometry(mode)
                    self.assertEqual((info["width"], info["height"]), (w, h))
                    self.assertEqual(len(data), w * h * 10 // 8)
                    self.assertEqual(preview.size, (w, h))
        finally:
            if original is not None:
                Image.Image.get_flattened_data = original

    def test_crc_rejection(self):
        asset, _, _ = scsimg.convert_image(self.image, 6, ROOT / "SCS-master-palette.rgb", "fit", False)
        corrupted = bytearray(asset); corrupted[-1] ^= 0x80
        with self.assertRaises(ValueError):
            scsimg.parse_asset(bytes(corrupted))

    def test_asset_extract_and_preview(self):
        asset, preview, _ = scsimg.convert_image(self.image, 6, ROOT / "SCS-master-palette.rgb", "contain", True)
        info, pal, data = scsimg.parse_asset(asset)
        self.assertEqual(len(pal),16)
        self.assertEqual(len(data),6400)
        self.assertEqual(preview.size,(128,100))


if __name__ == "__main__":
    unittest.main(verbosity=2)
