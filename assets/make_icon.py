#!/usr/bin/env python3
"""Generates assets/rpa7z.ico: an original icon (not derived from Ren'Py's
or 7-Zip's branding) for the .rpa file association and the installer.

Run inside the project's Docker build image (or any Python + Pillow
environment):
    pip install pillow
    python3 assets/make_icon.py
"""
import os

from PIL import Image, ImageDraw, ImageFont

OUT = os.path.join(os.path.dirname(__file__), "rpa7z.ico")

BG = (91, 58, 143, 255)      # plum -- distinct from 7-Zip's yellow and any VN-engine branding
BG_LIGHT = (124, 89, 176, 255)
FG = (245, 242, 250, 255)    # near-white glyph/text


def draw_base(size):
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    pad = max(1, round(size * 0.06))
    radius = max(2, round(size * 0.22))
    d.rounded_rectangle([pad, pad, size - 1 - pad, size - 1 - pad], radius=radius, fill=BG)

    # A simple archive-box glyph: body + a lid band + a small handle. Reads
    # fine down to 16px because it's just a few flat rectangles, no text.
    bx0, by0, bx1, by1 = size * 0.24, size * 0.40, size * 0.76, size * 0.80
    d.rounded_rectangle([bx0, by0, bx1, by1], radius=max(1, size * 0.03), fill=FG)
    lid_h = (by1 - by0) * 0.28
    d.rectangle([bx0, by0, bx1, by0 + lid_h], fill=BG_LIGHT)
    handle_w = (bx1 - bx0) * 0.22
    hx0 = (bx0 + bx1) / 2 - handle_w / 2
    d.rectangle([hx0, by0 + lid_h * 0.3, hx0 + handle_w, by0 + lid_h * 0.7], fill=BG)

    if size >= 48:
        try:
            font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
                                       size=round(size * 0.16))
        except OSError:
            font = ImageFont.load_default()
        text = "RPA"
        tb = d.textbbox((0, 0), text, font=font)
        tw, th = tb[2] - tb[0], tb[3] - tb[1]
        d.text((size / 2 - tw / 2 - tb[0], by1 + size * 0.03 - tb[1]), text, font=font, fill=FG)

    return img


def main():
    base = draw_base(256)
    sizes = [16, 24, 32, 48, 64, 128, 256]
    images = [draw_base(s) for s in sizes]
    base.save(OUT, format="ICO", sizes=[(s, s) for s in sizes],
              append_images=images[1:])
    print("wrote", OUT)


if __name__ == "__main__":
    main()
