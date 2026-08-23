#!/usr/bin/env python3
"""Rebuilds an .ico, PNG-compressing whichever frames come out smaller that
way and leaving the rest as-is.

The source .ico exported from Photoshop stores every frame as an
uncompressed BMP/DIB, which makes a full 16..256px set ~410KB -- more than
the entire Rpa7z.dll it gets embedded into. Windows has read PNG-compressed
frames inside .ico since Vista (well below this project's Win7+ target), and
for the big frames PNG is dramatically smaller with no quality loss (it's
lossless, and 32bpp RGBA alpha round-trips exactly).

Small frames are kept as original DIB bytes: at 16-32px a PNG's header and
chunk overhead can exceed the raw pixels, and old shell code paths are
happiest with real DIBs at those sizes.

Usage: optimize_ico.py <in.ico> <out.ico> [png_threshold_px]
"""
import io
import struct
import sys

from PIL import Image

PNG_SIG = b"\x89PNG\r\n\x1a\n"


def parse_ico(data):
    reserved, itype, count = struct.unpack_from("<HHH", data, 0)
    if itype != 1:
        raise SystemExit("not an icon file (type=%d)" % itype)
    frames = []
    for i in range(count):
        w, h, colors, res, planes, bpp, size, offset = struct.unpack_from(
            "<BBBBHHII", data, 6 + i * 16)
        frames.append({
            "w": w or 256,
            "h": h or 256,
            "colors": colors,
            "planes": planes,
            "bpp": bpp,
            "payload": data[offset:offset + size],
        })
    return frames


def main():
    src, dst = sys.argv[1], sys.argv[2]
    threshold = int(sys.argv[3]) if len(sys.argv) > 3 else 48

    with open(src, "rb") as f:
        data = f.read()
    frames = parse_ico(data)

    out = []
    for fr in frames:
        original = fr["payload"]
        chosen, kind = original, "DIB (kept)"

        if fr["w"] >= threshold and original[:8] != PNG_SIG:
            # Let Pillow decode this specific frame out of the .ico, then
            # re-encode it losslessly as PNG.
            im = Image.open(io.BytesIO(data))
            im.size = (fr["w"], fr["h"])
            im.load()
            im = im.convert("RGBA")
            buf = io.BytesIO()
            im.save(buf, format="PNG", optimize=True)
            candidate = buf.getvalue()
            if len(candidate) < len(original):
                chosen, kind = candidate, "PNG"
            else:
                kind = "DIB (PNG was bigger)"

        print("  %3dx%-3d  %8d -> %8d bytes  %s"
              % (fr["w"], fr["h"], len(original), len(chosen), kind))
        out.append((fr, chosen))

    # Reassemble: ICONDIR, then all ICONDIRENTRYs, then the payloads.
    count = len(out)
    header = struct.pack("<HHH", 0, 1, count)
    offset = 6 + count * 16
    entries, payloads = b"", b""
    for fr, payload in out:
        entries += struct.pack(
            "<BBBBHHII",
            0 if fr["w"] == 256 else fr["w"],
            0 if fr["h"] == 256 else fr["h"],
            fr["colors"], 0, fr["planes"] or 1, fr["bpp"],
            len(payload), offset)
        payloads += payload
        offset += len(payload)

    with open(dst, "wb") as f:
        f.write(header + entries + payloads)

    print("total: %d -> %d bytes (%.1f%% smaller)"
          % (len(data), 6 + count * 16 + len(payloads),
             100.0 * (1 - (6 + count * 16 + len(payloads)) / float(len(data)))))


if __name__ == "__main__":
    main()
