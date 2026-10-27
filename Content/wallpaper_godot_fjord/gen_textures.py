# SPDX-License-Identifier: BSD-3-Clause
# Usage: python gen_textures.py
# Makes the small helper textures: tileable noise for variation, a snow flake
# and the frost that spreads around the rune sword.
from pathlib import Path

import numpy as np
from PIL import Image

OUT = Path(__file__).parent / "textures"
rng = np.random.default_rng(3)


def smoothstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def fft_noise(size, falloff):
    # Filtered white noise in frequency space wraps around, so it tiles.
    f = np.fft.fftfreq(size)
    r = np.sqrt(f[:, None] ** 2 + f[None, :] ** 2)
    r[0, 0] = 1.0
    spec = np.fft.fft2(rng.standard_normal((size, size))) / r ** falloff
    spec[0, 0] = 0
    n = np.real(np.fft.ifft2(spec))
    return (n - n.min()) / (n.max() - n.min())


def flake(size=32):
    yy, xx = (np.mgrid[0:size, 0:size] + 0.5) / size - 0.5
    a = smoothstep(0.5, 0.0, np.sqrt(xx * xx + yy * yy) * 2) ** 1.5
    return np.dstack([np.ones((size, size, 3)), a[..., None]])


def frost(size=512):
    # Ice needles growing out from the centre, with side branches, over a soft rime.
    yy, xx = (np.mgrid[0:size, 0:size] + 0.5) / size * 2 - 1
    r = np.sqrt(xx * xx + yy * yy)
    a = np.zeros((size, size))
    for _ in range(45):
        ang = rng.uniform(0, 2 * np.pi)
        length = rng.uniform(0.3, 0.95)
        ox, oy = rng.uniform(-0.15, 0.15, 2)
        for side in (0.0, 0.5, -0.5):
            d = np.array([np.cos(ang + side), np.sin(ang + side)])
            start = np.array([ox, oy]) + (rng.uniform(0.2, 0.6) * length * np.array([np.cos(ang), np.sin(ang)]) if side else 0)
            px, py = xx - start[0], yy - start[1]
            along = px * d[0] + py * d[1]
            across = np.abs(px * d[1] - py * d[0])
            ln = length * (0.35 if side else 1.0)
            needle = (along > 0) & (along < ln)
            width = 0.006 * np.clip(1 - along / ln, 0, 1)
            a = np.maximum(a, needle * smoothstep(width + 0.004, width, across) * np.clip(1 - along / ln, 0, 1) ** 0.5)
    rime = smoothstep(0.35, 0.75, fft_noise(size, 1.4)) * 0.45
    alpha = np.clip(a + rime, 0, 1) * smoothstep(1.0, 0.25, r)
    # Premultiplied: the decal's emission ignores alpha.
    rgb = alpha[..., None] * np.array([0.85, 0.95, 1.0])
    return np.dstack([rgb, alpha[..., None]])


def noise(size=512):
    return np.stack([fft_noise(size, 1.8), fft_noise(size, 1.2), fft_noise(size, 0.6)], -1)


OUT.mkdir(exist_ok=True)
Image.fromarray((noise() * 255).astype(np.uint8)).save(OUT / "noise.png", optimize=True)
Image.fromarray((flake() * 255).astype(np.uint8), "RGBA").save(OUT / "flake.png", optimize=True)
Image.fromarray((frost() * 255).astype(np.uint8), "RGBA").save(OUT / "frost.png", optimize=True)
