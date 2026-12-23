#!/usr/bin/env python3
"""A channel's bug (mosca) for the TV: a small logo it blends over the corner of the picture.

    tools/make_bug.py <logo.png> <channel id> <out_dir> [--width 64]
    tools/make_bug.py --self-test

Writes <out_dir>/<channel id>.bug (put it in /retrotv/logos/ on the card) and a <id>.bug.png preview. Then
give the channel `"bug": "<channel id>"` in channels.json. The logo needs a transparent background (the
cream or white one works best on video). Format, in src/media/Bug.h: "BUG1", width u16 LE, height u16 LE,
RGB565 pixels high byte first, alpha bytes. Needs Pillow.
"""
import struct, sys
from pathlib import Path

from PIL import Image

MAX_W, MAX_H = 128, 64


def bug_bytes(im, width):
    im = im.convert("RGBA")
    box = im.getchannel("A").getbbox()
    if box is None:
        raise SystemExit("the logo is fully transparent")
    im = im.crop(box)
    width = min(width, MAX_W)
    height = max(1, round(im.height * width / im.width))
    if height > MAX_H:
        height = MAX_H
        width = max(1, round(im.width * height / im.height))
    im = im.resize((width, height), Image.LANCZOS)
    px = im.tobytes()
    rgb, alpha = bytearray(), bytearray()
    for i in range(0, len(px), 4):
        r, g, b, a = px[i:i + 4]
        v = (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)
        rgb += struct.pack(">H", v)  # as the panel takes it
        alpha.append(a)
    return b"BUG1" + struct.pack("<HH", width, height) + bytes(rgb) + bytes(alpha), im


def self_test():
    im = Image.new("RGBA", (200, 100), (0, 0, 0, 0))
    im.paste((255, 0, 0, 255), (50, 25, 150, 75))  # a 100x50 red box inside transparent padding
    data, small = bug_bytes(im, 64)
    assert data[:4] == b"BUG1" and struct.unpack("<HH", data[4:8]) == (64, 32), data[:8]
    assert len(data) == 8 + 64 * 32 * 3
    assert data[8:10] == b"\xf8\x00"  # red, high byte first
    assert data[8 + 64 * 32 * 2] == 255  # opaque
    tall = Image.new("RGBA", (10, 200), (255, 255, 255, 255))
    w, h = struct.unpack("<HH", bug_bytes(tall, 64)[0][4:8])
    assert (w, h) == (3, 64), (w, h)  # too tall: limited by the height
    print("make_bug self-test: OK")


def main(argv):
    if argv[:1] == ["--self-test"]:
        return self_test()
    width = 64
    if "--width" in argv:
        i = argv.index("--width")
        width = int(argv[i + 1])
        del argv[i:i + 2]
    if len(argv) != 3:
        sys.exit(__doc__)
    logo, channel, out_dir = argv
    data, preview = bug_bytes(Image.open(logo), width)
    out = Path(out_dir)
    out.mkdir(parents=True, exist_ok=True)
    (out / f"{channel}.bug").write_bytes(data)
    preview.save(out / f"{channel}.bug.png")
    print(f"{out / (channel + '.bug')}: {struct.unpack('<HH', data[4:8])[0]}x{struct.unpack('<HH', data[4:8])[1]}, {len(data)} bytes")


if __name__ == "__main__":
    main(sys.argv[1:])
