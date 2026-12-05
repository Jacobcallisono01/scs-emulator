#!/usr/bin/env python3
"""Verify that repeated --chr inputs are linked into one ordered CHR image."""
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from scsformat import unpack


def main() -> int:
    with tempfile.TemporaryDirectory(prefix="scs-chr-link-") as tmp:
        root = Path(tmp)
        prg = root / "game.bin"
        chr_a = root / "background.chr"
        chr_b = root / "sprites.chr"
        cart = root / "combined.scs"
        prg.write_bytes(bytes([0xEA]) * 4096)
        chr_a.write_bytes(bytes((i * 3) & 0xFF for i in range(16384)))
        chr_b.write_bytes(bytes((255 - i) & 0xFF for i in range(8192)))
        subprocess.run(
            [sys.executable, str(ROOT / "scsbuild.py"), "pack", str(prg),
             "-o", str(cart), "--chr", str(chr_a), "--chr", str(chr_b)],
            cwd=ROOT, check=True, capture_output=True, text=True,
        )
        mapper, vram, flags, packed_prg, packed_chr = unpack(cart.read_bytes())
        assert mapper == 0 and vram == 8 and flags == 0
        assert packed_prg == prg.read_bytes()
        assert packed_chr == chr_a.read_bytes() + chr_b.read_bytes()
        print("PASS: repeated --chr images concatenate in command-line order")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
