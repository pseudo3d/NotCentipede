"""Stack PPM images vertically into one PNG, cropped to a maximum width.

Usage: python ppm_montage.py <out.png> <scale> <max_width> <in.ppm> [...]
A dark 2-pixel separator goes between images.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ppm2png import read_ppm, write_png  # noqa: E402


def main():
    out, scale, max_w = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    imgs = [read_ppm(p) for p in sys.argv[4:]]
    width = min(max_w, max(w for w, _, _ in imgs))
    rows = []
    for w, h, rgb in imgs:
        for y in range(h):
            row = rgb[y * w * 3:(y * w + min(w, width)) * 3]
            rows.append(row + b"\x30\x30\x30" * (width - min(w, width)))
        rows.extend([b"\x80\x00\x80" * width] * 2)
    write_png(out, width, len(rows), b"".join(rows), scale)


if __name__ == "__main__":
    main()
