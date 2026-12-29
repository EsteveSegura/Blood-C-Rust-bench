#!/usr/bin/env python3
"""Generates the fixed set of 50 PNGs (deterministic: fixed seed, no downloads). Usage: gen_images.py OUTDIR"""
import sys, os, hashlib
import numpy as np
from multiprocessing import Pool
from PIL import Image, ImageDraw
OUT = sys.argv[1]
SIZES = [(1920, 1080)] * 34 + [(2560, 1440)] * 11 + [(3840, 2160)] * 5

def octaves(rng, w, h, lo, hi, decay):
    """Fractal noise 0..1: sum of rescaled random grids (approximates the 1/f spectrum of a photo)."""
    acc = np.zeros((h, w), np.float32); amp = 1.0; tot = 0
    for o in range(lo, hi):
        g = rng.random((max(2, h * 2**o // 1024 + 2), max(2, w * 2**o // 1024 + 2)), dtype=np.float32)
        acc += amp * np.asarray(Image.fromarray(g).resize((w, h), Image.BICUBIC)); tot += amp; amp *= decay
    return acc / tot

def photo(rng, w, h):
    base = octaves(rng, w, h, 2, 10, 0.55)
    ch = [np.clip((base * .75 + octaves(rng, w, h, 1, 5, .5) * .25 - .5) * 2.2 + .5, 0, 1) for _ in range(3)]
    noise = rng.normal(0, 2.0, (h, w, 1)).astype(np.float32)  # sensor grain
    return np.clip(np.stack(ch, -1) * 255 + noise, 0, 255).astype(np.uint8)

def ui(rng, w, h):
    im = Image.new("RGB", (w, h), tuple(int(v) for v in rng.integers(200, 256, 3))); d = ImageDraw.Draw(im)
    for _ in range(60):
        x, y = int(rng.integers(0, w)), int(rng.integers(0, h)); s = rng.integers(30, 500, 2)
        d.rounded_rectangle([x, y, x + int(s[0]), y + int(s[1])], 12, fill=tuple(int(v) for v in rng.integers(0, 256, 3)))
    for _ in range(900):
        x, y = int(rng.integers(0, w)), int(rng.integers(0, h))
        d.text((x, y), "".join(chr(c) for c in rng.integers(97, 123, 24)), fill=tuple(int(v) for v in rng.integers(0, 120, 3)))
    return np.asarray(im)

def alpha(rng, w, h):
    m = Image.new("L", (w, h), 0); d = ImageDraw.Draw(m)
    for _ in range(12):
        x, y = int(rng.integers(0, w)), int(rng.integers(0, h)); r = int(rng.integers(100, h // 2))
        d.ellipse([x - r, y - r, x + r, y + r], fill=int(rng.integers(120, 256)))
    ramp = np.linspace(0, 255, w, dtype=np.float32)[None, :]
    return np.maximum(np.asarray(m), (ramp * .5)).astype(np.uint8)

def one(i):
    w, h = SIZES[i]; rng = np.random.Generator(np.random.PCG64(1000 + i))
    kind = "ui" if i % 5 == 4 else "photo"; a = i % 2 == 1
    px = (ui if kind == "ui" else photo)(rng, w, h)
    if a: px = np.dstack([px, alpha(rng, w, h)])
    name = f"{i:02d}_{kind}_{'rgba' if a else 'rgb'}_{w}x{h}.png"
    Image.fromarray(px).save(os.path.join(OUT, name))
    return f"{hashlib.sha256(px.tobytes()).hexdigest()}  {name}"

if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    with Pool(3) as p: lines = p.map(one, range(len(SIZES)), chunksize=1)
    open(os.path.join(OUT, "MANIFEST.sha256-pixels"), "w").write("\n".join(lines) + "\n")
