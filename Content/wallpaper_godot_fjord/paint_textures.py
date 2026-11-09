# SPDX-License-Identifier: BSD-3-Clause
# Usage: OPENROUTER_API_KEY=... python paint_textures.py <raw folder> [name ...]
# Paints the textures and props with Nano Banana Pro (google/gemini-3-pro-image)
# through OpenRouter. Raw images are kept in <raw folder> and reused on the next
# run, so delete one there to paint it again. Each tiling texture is painted
# twice and stitched along the cheapest seams so it repeats without a visible
# edge. Props are painted on black and cut out.
import base64
import json
import os
import sys
import urllib.request
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage

OUT = Path(__file__).parent / "textures"
MODEL = "google/gemini-3-pro-image"
STYLE = ("Seamless tileable hand-painted texture in the exact style of World of Warcraft: Wrath of the Lich King (2008) "
         "environment art. Bold painterly brush strokes, painted highlights on upper edges and deep dark painted crevices, "
         "large readable shapes, flat orthographic view, even lighting, no perspective, no shadows cast across, no text, "
         "texture only, fills the whole frame. ")
PROP_STYLE = ("Game asset, in the exact hand-painted style of World of Warcraft: Wrath of the Lich King (2008), painterly, "
              "bold painted highlights and shadows. Isolated on a pure flat black background, nothing else, no ground, "
              "no cast shadow, no text, fully inside the frame with margin. ")
TEXTURES = {
    "cliff_cold": "Howling Fjord sheer cliff face rock: tall vertical fractured granite slabs and layered strata, cold "
                  "slate grey and blue-violet stone with a few warm tan streaks, only rock, no dirt, no grass.",
    "cliff_ground": "Natural Northrend mountain slope seen from above, NOT paving, NOT cobblestones, NOT tiles: rough "
                    "irregular grey-violet bedrock with organic shapes, frosty olive moss and dry tan grass tufts, small "
                    "snow patches.",
    "cave_warm": "Natural cave wall rock, NOT bricks, NOT masonry, no rows: irregular organic boulder-like rock bulges "
                 "and jagged fractures of very different sizes, warm umber, brown and ochre with dusty highlights, deep "
                 "dark crevices.",
    "dirt": "Cave floor seen from above: packed warm brown earth with scattered flat stones, pebbles, a few dry straw "
            "bits and cracks.",
    "snow": "Fresh snow seen from above: soft wind-blown snow drifts and ripples, pale blue-white with lavender-blue "
            "painted shadows, subtle sparkle.",
    "fur": "Brown grizzly bear fur pelt seen from above, long flowing hand-painted fur strands all combed in one "
           "direction, warm brown with lighter tips, no pattern of rows.",
}
PROPS = {
    "sword": ("9:16", 1024, "A single Nordic longsword, perfectly straight, pointing straight down, perfectly "
              "vertical and centered, seen exactly from the front, orthographic, symmetrical. Broad steel blade with "
              "cold blue-silver painted highlights, a row of softly glowing icy cyan Norse runes engraved down the "
              "middle of the blade, a light dusting of frost along the edges. Simple plain straight iron crossguard bar "
              "with rounded ends, no spikes, no wings, no claws, a plain leather-wrapped grip and a simple round iron "
              "pommel."),
    "antlers": ("1:1", 512, "Bleached stag skull with a large wide rack of branching antlers, seen from the front, "
                "slightly from above, symmetrical, bone white and pale tan with weathered painted details."),
    "nest": ("4:3", 512, "A cozy bird nest woven from twigs and straw with three pale blue speckled eggs inside, seen "
             "from the side and slightly above, a few feathers."),
}


def generate(prompt, aspect, path):
    if path.exists():
        return Image.open(path).convert("RGB")
    body = {"model": MODEL, "messages": [{"role": "user", "content": prompt}], "modalities": ["image", "text"],
            "image_config": {"aspect_ratio": aspect, "image_size": "2K" if aspect == "9:16" else "1K"}}
    req = urllib.request.Request("https://openrouter.ai/api/v1/chat/completions", json.dumps(body).encode(),
                                 {"Content-Type": "application/json",
                                  "Authorization": "Bearer " + os.environ["OPENROUTER_API_KEY"]})
    with urllib.request.urlopen(req, timeout=600) as r:
        url = json.load(r)["choices"][0]["message"]["images"][0]["image_url"]["url"]
    path.write_bytes(base64.b64decode(url.split(",", 1)[1]))
    return Image.open(path).convert("RGB")


def min_path(cost):
    # Dynamic programming top-to-bottom path through cost (rows x cols).
    h, w = cost.shape
    acc = cost.copy()
    back = np.zeros((h, w), int)
    for y in range(1, h):
        prev = acc[y - 1]
        cand = np.stack([np.roll(prev, 1), prev, np.roll(prev, -1)])
        cand[0, 0] = np.inf
        cand[2, -1] = np.inf
        idx = np.argmin(cand, 0)
        back[y] = np.arange(w) + idx - 1
        acc[y] += cand[idx, np.arange(w)]
    path = np.zeros(h, int)
    path[-1] = int(np.argmin(acc[-1]))
    for y in range(h - 1, 0, -1):
        path[y - 1] = back[y, path[y]]
    return path


def tile_x(a, b):
    # Columns between two cheap seams come from a; the outer columns come from b
    # shifted by half, which wraps. b's own seam sits in the middle, under a.
    # Using a second image avoids repeating a's content at half a tile.
    n = a.shape[1]
    rolled = np.roll(b, n // 2, 1)
    # Prefer cutting where both look alike and through dark areas, where a seam hides best.
    cost = np.abs(a - rolled).sum(-1) + 0.5 * (a.sum(-1) + rolled.sum(-1)) / 6
    lo, hi = int(n * 0.1), int(n * 0.3)
    left = lo + min_path(cost[:, lo:hi])
    right = n - hi + min_path(cost[:, n - hi:n - lo])
    xx = np.arange(n)[None, :]
    inside = (xx > left[:, None]) & (xx < right[:, None])
    m = Image.fromarray((inside * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.5))
    m = np.asarray(m, dtype=np.float32)[..., None] / 255
    return a * m + rolled * (1 - m)


def make_tileable(img_a, img_b):
    a = np.asarray(img_a, dtype=np.float32) / 255
    b = np.asarray(img_b, dtype=np.float32) / 255
    h1 = tile_x(a, b)
    h2 = tile_x(b, a)
    t = lambda x: x.transpose(1, 0, 2)
    out = t(tile_x(t(h1), t(h2)))
    return Image.fromarray((np.clip(out, 0, 1) * 255).astype(np.uint8))


def flatten(img):
    # Remove soft vignettes and light falloff, or the tiling shows as a grid.
    a = np.asarray(img, np.float32)
    n = img.width
    tiled = Image.new("RGB", (n * 3, n * 3))
    for x in range(3):
        for y in range(3):
            tiled.paste(img, (x * n, y * n))
    blur = np.asarray(tiled.filter(ImageFilter.GaussianBlur(120)), np.float32)[n:2 * n, n:2 * n]
    lum = blur.mean(-1, keepdims=True)
    return Image.fromarray(np.clip(a / np.maximum(lum, 1) * lum.mean(), 0, 255).astype(np.uint8))


def cutout(img, size):
    a = np.asarray(img, np.float32)
    m = a.max(-1) > 28
    # The model sometimes paints a thin frame around the image.
    m[:12] = m[-12:] = False
    m[:, :12] = m[:, -12:] = False
    lab, n = ndimage.label(m)
    sizes = ndimage.sum(m, lab, range(1, n + 1))
    keep = np.isin(lab, 1 + np.nonzero(sizes > sizes.max() * 0.02)[0])
    keep = ndimage.binary_fill_holes(ndimage.binary_closing(keep, iterations=3))
    alpha = ndimage.gaussian_filter(ndimage.binary_erosion(keep, iterations=2).astype(np.float32), 1.2)
    ys, xs = np.nonzero(keep)
    out = Image.fromarray(np.dstack([a, alpha * 255]).astype(np.uint8), "RGBA")
    out = out.crop((xs.min() - 8, ys.min() - 8, xs.max() + 8, ys.max() + 8))
    out.thumbnail((size, size), Image.LANCZOS)
    return out


def glow_map(img):
    # The cyan runes alone, for the emission of the sword decal.
    a = np.asarray(img, np.float32) / 255
    rune = np.clip((np.minimum(a[..., 1], a[..., 2]) - a[..., 0] - 0.12) / 0.23, 0, 1)
    rune *= np.clip((np.maximum(a[..., 1], a[..., 2]) - 0.45) / 0.35, 0, 1) * a[..., 3]
    rgb = rune[..., None] * np.array([0.4, 0.9, 1.0])
    return Image.fromarray((np.dstack([rgb, rune]) * 255).astype(np.uint8), "RGBA")


def main():
    raw = Path(sys.argv[1])
    raw.mkdir(exist_ok=True)
    for name in sys.argv[2:] or list(TEXTURES) + list(PROPS):
        if name in TEXTURES:
            a = generate(STYLE + TEXTURES[name], "1:1", raw / f"{name}_1.png")
            b = generate(STYLE + TEXTURES[name] + " Variation two.", "1:1", raw / f"{name}_2.png")
            flatten(make_tileable(a, b)).save(OUT / f"{name}.jpg", quality=92)
        else:
            aspect, size, prompt = PROPS[name]
            prop = cutout(generate(PROP_STYLE + prompt, aspect, raw / f"{name}.png"), size)
            prop.save(OUT / f"{name}.png", optimize=True)
            if name == "sword":
                glow_map(prop).save(OUT / "sword_glow.png", optimize=True)
        print("saved", name, flush=True)


main()
