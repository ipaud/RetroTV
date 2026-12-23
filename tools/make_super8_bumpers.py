#!/usr/bin/python3
"""Four 5 s film-projector bumpers (cortinillas) for the SUPER8 channel, drawn from the logo.

    tools/make_super8_bumpers.py assets/super8_c.png assets/transiciones

Writes 01_proyector.mp4 ... 04_obturador.mp4 (640x480, 24 fps, with a projector hum), ready for
tools/convert_video.sh. Needs Pillow and numpy; ffmpeg draws no frames, it only encodes them.
Drop them between the films in the channel's folder: episodes play in name order.
"""
import math, subprocess, sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

W, H, FPS, SECS = 640, 480, 24, 5
N = FPS * SECS
CREAM = np.array([250, 244, 228], np.float32)
AMBER = np.array([255, 176, 70], np.float32)
FONT = "/System/Library/Fonts/Supplemental/Impact.ttf"
rng = np.random.default_rng(8)


def load_logo(path):
    im = Image.open(path).convert("RGBA")
    im = im.crop(im.getchannel("A").getbbox())
    w = int(W * 0.82)
    return im.resize((w, int(im.height * w / im.width)), Image.LANCZOS)


def ease(x):  # smoothstep
    x = min(1.0, max(0.0, x))
    return x * x * (3 - 2 * x)


def window(t, a, b, c, d):  # 0 before a, up to 1 at b, 1 until c, down to 0 at d
    return ease((t - a) / (b - a)) * (1 - ease((t - c) / (d - c)))


def paste_logo(canvas, logo, alpha, dx=0, dy=0, tint=CREAM):
    """canvas float HxWx3; the logo's mask times alpha, drawn in `tint`."""
    mask = Image.new("L", (W, H), 0)
    mask.paste(logo.getchannel("A"), ((W - logo.width) // 2 + int(dx), (H - logo.height) // 2 + int(dy)))
    m = (np.asarray(mask, np.float32) / 255.0 * alpha)[..., None]
    canvas[:] = canvas * (1 - m) + tint * m


def film_look(img, t, flicker=0.10, weave=True):
    """Grain, flicker, vignette, hair scratches and dust: the 'old projector' pass."""
    img = img * (1 + (rng.random() - 0.5) * 2 * flicker)
    img = img + rng.normal(0, 9, (H, W, 1))
    yy, xx = np.mgrid[0:H, 0:W]
    r = np.hypot((xx - W / 2) / (W / 2), (yy - H / 2) / (H / 2))
    img = img * (1 - 0.45 * np.clip(r - 0.35, 0, 1)[..., None] ** 1.4)
    if rng.random() < 0.35:  # vertical scratch
        x = int(rng.integers(0, W))
        img[:, x:x + 1] = img[:, x:x + 1] * 0.4 + 255 * 0.5
    for _ in range(int(rng.integers(0, 4))):  # dust
        x, y = int(rng.integers(0, W)), int(rng.integers(0, H))
        img[y:y + 2, x:x + 3] *= 0.2
    return np.clip(img, 0, 255)


def base(color=(14, 10, 8)):
    return np.ones((H, W, 3), np.float32) * np.array(color, np.float32)


def frame_proyector(i, logo):
    t = i / FPS
    img = base()
    lamp = window(t, 0.2, 1.1, 4.0, 4.8)
    yy, xx = np.mgrid[0:H, 0:W]
    glow = np.exp(-(((xx - W / 2) / 300) ** 2 + ((yy - H / 2) / 230) ** 2))[..., None]
    img = img + AMBER * glow * 0.32 * lamp
    jitter = (rng.random() - 0.5) * 6 * lamp
    paste_logo(img, logo, window(t, 0.8, 2.0, 3.8, 4.7) * (0.85 + 0.15 * rng.random()), dy=jitter)
    return film_look(img, t, flicker=0.14 * lamp + 0.02)


def frame_cuenta(i, logo):
    t = i / FPS
    img = base((26, 22, 18))
    cx, cy = W // 2, H // 2
    count = 5 - int(t)  # 5,4,3,2,1 then the logo takes over at the end
    if t < 4.0:
        pil = Image.new("RGB", (W, H), (0, 0, 0))
        d = ImageDraw.Draw(pil)
        d.ellipse([cx - 190, cy - 190, cx + 190, cy + 190], outline=(250, 244, 228), width=7)
        d.ellipse([cx - 150, cy - 150, cx + 150, cy + 150], outline=(250, 244, 228), width=3)
        d.line([cx - 230, cy, cx + 230, cy], fill=(250, 244, 228), width=3)
        d.line([cx, cy - 230, cx, cy + 230], fill=(250, 244, 228), width=3)
        sweep = (t % 1.0) * 360
        d.pieslice([cx - 190, cy - 190, cx + 190, cy + 190], -90, -90 + sweep, fill=(90, 80, 66))
        d.text((cx, cy), str(count), font=ImageFont.truetype(FONT, 230), fill=(250, 244, 228), anchor="mm")
        lines = np.asarray(pil, np.float32)
        img = np.maximum(img, lines * (1 - ease((t - 3.6) / 0.4)))
    paste_logo(img, logo, window(t, 3.7, 4.2, 4.7, 5.0))
    return film_look(img, t, flicker=0.08)


def frame_tira(i, logo):
    t = i / FPS
    img = base((18, 14, 11))
    strip_h, hole = 300, 26
    slide = (1 - ease(t / 2.2)) * W * 1.1 - ease((t - 3.8) / 1.2) * W * 1.1
    strip = np.zeros((strip_h, W, 3), np.float32) + np.array([38, 30, 24], np.float32)
    pitch = 52
    off = int(slide * 0.5) % pitch
    for k in range(-1, W // pitch + 2):
        x = k * pitch + off
        for y in (14, strip_h - 14 - hole):
            strip[y:y + hole, max(x, 0):max(x + 28, 0)] = 235
    y0 = H // 2 - strip_h // 2
    img[y0:y0 + strip_h] = strip
    paste_logo(img, logo, window(t, 1.6, 2.6, 3.6, 4.4), dx=slide * 0.15 * (1 - window(t, 1.6, 2.6, 3.6, 4.4)))
    return film_look(img, t, flicker=0.07)


def frame_obturador(i, logo):
    t = i / FPS
    img = base((8, 6, 5))
    inner = np.zeros((H, W, 3), np.float32) + AMBER * 0.55 + np.array([20, 14, 8], np.float32)
    paste_logo(inner, logo, 1.0, tint=np.array([44, 24, 14], np.float32))
    yy, xx = np.mgrid[0:H, 0:W]
    r = np.hypot(xx - W / 2, yy - H / 2)
    radius = 420 * (ease(t / 1.6) * (1 - ease((t - 3.4) / 1.4)))
    mask = np.clip((radius - r) / 3 + 0.5, 0, 1)[..., None]
    img = img * (1 - mask) + inner * mask
    return film_look(img, t, flicker=0.10)


STYLES = [("01_proyector", frame_proyector), ("02_cuenta", frame_cuenta), ("03_tira", frame_tira),
          ("04_obturador", frame_obturador)]


def render(name, fn, logo, out_dir):
    audio = (f"anoisesrc=c=brown:a=0.9:d={SECS},lowpass=f=240,tremolo=f=24:d=0.7,"
             f"afade=t=in:d=0.4,afade=t=out:st={SECS - 0.8}:d=0.8,volume=2.2")
    enc = subprocess.Popen(
        ["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}", "-r", str(FPS),
         "-i", "-", "-f", "lavfi", "-i", audio, "-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", "18",
         "-c:a", "aac", "-shortest", str(out_dir / f"{name}.mp4")], stdin=subprocess.PIPE)
    for i in range(N):
        enc.stdin.write(fn(i, logo).astype(np.uint8).tobytes())
    enc.stdin.close()
    if enc.wait():
        sys.exit(f"ffmpeg failed on {name}")


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    logo = load_logo(sys.argv[1])
    out = Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    for name, fn in STYLES:
        render(name, fn, logo, out)
        print("made", out / f"{name}.mp4")


if __name__ == "__main__":
    main()
