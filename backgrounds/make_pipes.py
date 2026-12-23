#!/usr/bin/env python3
"""Draws backgrounds/pipes.jpg, the board's default background: metal pipes and
wires in front of a riveted plate.  Only needed to change the picture.

    python3 backgrounds/make_pipes.py [output] [width]

Needs numpy, scipy and Pillow.  Places are in the board's 1280x720 coordinates.
"""
import os
import sys

import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, shift

out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "pipes.jpg")
W = int(sys.argv[2]) if len(sys.argv) > 2 else 2560
H = W * 9 // 16
S = W / 1280.0
rng = np.random.default_rng(7)
LIGHT = np.array([-0.45, -0.65, 0.62])
LIGHT /= np.linalg.norm(LIGHT)


def noise(size_x, size_y=None):
    """Smooth noise around 0, about 1 high, with features of this size."""
    n = gaussian_filter(rng.standard_normal((H, W)), ((size_y or size_x) * S, size_x * S), mode="wrap")
    return n / n.std()


GRIME = noise(38)
SPOTS = noise(4)
GRAIN = noise(0.5)


def shade(color, nx, ny, metal, grain=0.03):
    """Light a surface: metal reflects a bright room above and a dark floor."""
    nz = np.sqrt(np.clip(1 - nx * nx - ny * ny, 0, 1))
    facing = np.clip(nx * LIGHT[0] + ny * LIGHT[1] + nz * LIGHT[2], 0, 1)
    half = LIGHT + np.array([0, 0, 1])
    half /= np.linalg.norm(half)
    shine = np.clip(nx * half[0] + ny * half[1] + nz * half[2], 0, 1)
    across = nx * 0.55 + ny * 0.83
    room = np.exp(-((across + 0.55) / 0.16) ** 2) + 0.35 * np.exp(-((across - 0.72) / 0.12) ** 2)
    light = 0.16 + 0.75 * facing + metal * 0.55 * room
    rgb = np.asarray(color)[None, :] * light[:, None]
    rgb += (metal * 0.6 * shine ** 40 + (1 - metal) * 0.35 * shine ** 60)[:, None]
    return rgb


def path(points, bend):
    """Corners joined by straight runs and round elbows, as points 2 apart."""
    p = [np.array(q, float) for q in points]
    line = [p[0]]
    for a, b, c in zip(p, p[1:], p[2:]):
        r = min(bend, np.linalg.norm(b - a) / 2, np.linalg.norm(c - b) / 2)
        start = b + (a - b) / np.linalg.norm(a - b) * r
        end = b + (c - b) / np.linalg.norm(c - b) * r
        middle = start + end - b
        t = np.linspace(0, np.pi / 2, 24)[:, None]
        line += list(middle + (start - middle) * np.cos(t) + (end - middle) * np.sin(t))
    line.append(p[-1])
    return np.array(line)


def wire_path(points):
    """A smooth curve through the points (Catmull-Rom)."""
    p = np.array([points[0]] + list(points) + [points[-1]], float)
    t = np.linspace(0, 1, 24, endpoint=False)[:, None]
    parts = [0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t ** 2 + (3 * b - a - 3 * c + d) * t ** 3)
             for a, b, c, d in zip(p, p[1:], p[2:], p[3:])]
    return np.vstack(parts + [p[-2:-1]])


def measure(line, radius):
    """For each pixel near the line: how far off it is (signed, as a part of
    the radius), how far along, and which way across the line is."""
    line = line * S
    reach = radius * S + 2
    best = np.full((H, W), np.inf)
    side = np.zeros((H, W))
    along = np.zeros((H, W))
    ax = np.zeros((H, W))
    ay = np.zeros((H, W))
    done = 0.0
    for a, b in zip(line, line[1:]):
        d = b - a
        length = np.linalg.norm(d)
        if length < 1e-6:
            continue
        d /= length
        x0, x1 = int(max(min(a[0], b[0]) - reach, 0)), int(min(max(a[0], b[0]) + reach + 1, W))
        y0, y1 = int(max(min(a[1], b[1]) - reach, 0)), int(min(max(a[1], b[1]) + reach + 1, H))
        if x0 < x1 and y0 < y1:
            y, x = np.mgrid[y0:y1, x0:x1]
            px, py = x - a[0], y - a[1]
            t = np.clip(px * d[0] + py * d[1], 0, length)
            off = np.hypot(px - t * d[0], py - t * d[1])
            box = np.s_[y0:y1, x0:x1]
            near = off < best[box]
            best[box] = np.where(near, off, best[box])
            side[box] = np.where(near, -px * d[1] + py * d[0], side[box])
            along[box] = np.where(near, done + t, along[box])
            ax[box] = np.where(near, -d[1], ax[box])
            ay[box] = np.where(near, d[0], ay[box])
        done += length
    return best / S, side / S, along / S, ax, ay


def shadow(image, cover, depth, strength):
    """Darken what's behind, down and right of what's in front."""
    dark = gaussian_filter(shift(cover, (depth * S, depth * 0.7 * S), order=1), depth * 0.5 * S)
    image *= (1 - strength * np.clip(dark, 0, 1))[..., None]


def paint(image, cover, rgb, inside):
    image[inside] = image[inside] * (1 - cover[inside, None]) + rgb * cover[inside, None]


def tube(image, line, radius, color, metal=1.0, rust=0.0, depth=None, stripes=0):
    off, side, along, ax, ay = measure(line, radius)
    cover = np.clip((radius - off) * S + 0.5, 0, 1)
    shadow(image, cover, depth or radius * 0.7, 0.75)
    inside = cover > 0
    n = np.clip(side / radius, -0.999, 0.999)[inside]
    rgb = shade(color, n * ax[inside], n * ay[inside], metal)
    dirt = 1 + 0.10 * GRIME[inside] + 0.03 * GRAIN[inside]
    if stripes:
        dirt *= 0.80 + 0.2 * (np.sin(along[inside] * 2 * np.pi / stripes + n * 2) > -0.6)
    rgb *= dirt[:, None]
    if rust:
        spot = np.clip((SPOTS[inside] * 0.5 + GRIME[inside] * 0.8 - 1.3 + rust) * 1.6, 0, 0.85)[:, None]
        rusty = shade((0.42, 0.20, 0.09), n * ax[inside], n * ay[inside], 0.05)
        rgb = rgb * (1 - spot) + rusty * (1 + 0.14 * SPOTS[inside])[:, None] * spot
    paint(image, cover, rgb, inside)


def bolt(image, x, y, r, color=(0.5, 0.5, 0.5)):
    yy, xx = np.mgrid[0:H, 0:W][:, max(int((y - 3 * r) * S), 0):int((y + 3 * r) * S), max(int((x - 3 * r) * S), 0):int((x + 3 * r) * S)]
    if xx.size == 0:
        return
    view = image[yy[0, 0]:yy[-1, 0] + 1, xx[0, 0]:xx[0, -1] + 1]
    dx, dy = xx / S - x, yy / S - y
    dark = np.exp(-np.maximum(np.hypot(dx - r * 0.35, dy - r * 0.5) - r, 0) ** 2 / (r * r * 0.15))
    view *= (1 - 0.6 * dark)[..., None]
    off = np.hypot(dx, dy)
    cover = np.clip((r - off) * S + 0.5, 0, 1)
    inside = cover > 0
    paint(view, cover, shade(color, (dx / r * 0.8)[inside].clip(-0.7, 0.7), (dy / r * 0.8)[inside].clip(-0.7, 0.7), 0.7), inside)


def collar(image, x, y, across, radius, color, width=13):
    """A flange around a pipe; across is True on a pipe that runs left to right."""
    r = radius * 1.28
    for o in (-width * 0.55, width * 0.55):
        a, b = ((x + o - width * 0.22, y), (x + o + width * 0.22, y)) if across else ((x, y + o - width * 0.22), (x, y + o + width * 0.22))
        block(image, a, b, r, width * 0.46, color)
    for k in (-0.62, 0.0, 0.62):
        for o in (-width * 0.55, width * 0.55):
            bolt(image, *((x + o, y + k * r) if across else (x + k * r, y + o)), max(radius * 0.11, 1.8))


def block(image, a, b, r, half, color):
    """A short piece of cylinder with square ends."""
    a, b = np.array(a), np.array(b)
    c, d = (a + b) / 2, (b - a) / np.linalg.norm(b - a)
    yy, xx = np.mgrid[0:H, 0:W] / S
    t = (xx - c[0]) * d[0] + (yy - c[1]) * d[1]
    s = -(xx - c[0]) * d[1] + (yy - c[1]) * d[0]
    cover = np.clip((r - np.abs(s)) * S + 0.5, 0, 1) * np.clip((half - np.abs(t)) * S + 0.5, 0, 1)
    shadow(image, cover, 4, 0.6)
    inside = cover > 0
    n = np.clip(s / r, -0.999, 0.999)[inside]
    edge = np.clip(np.abs(t[inside]) / half, 0, 1) ** 8 * np.sign(t[inside]) * 0.5
    rgb = shade(color, -n * d[1] + edge * d[0] * 0.6, n * d[0] + edge * d[1] * 0.6, 0.9)
    paint(image, cover, rgb * (1 + 0.08 * GRIME[inside])[:, None], inside)


def plate():
    """The wall: brushed steel sheets with seams and rivets."""
    tone = 0.17 + 0.018 * GRIME + 0.012 * noise(30, 0.6) + 0.008 * GRAIN
    image = tone[..., None] * np.array([0.92, 1.0, 1.08])
    rust = np.clip((noise(60) + 0.5 * SPOTS - 1.1) * 0.35, 0, 0.6)[..., None]
    image = image * (1 - rust) + np.array([0.20, 0.10, 0.05]) * rust
    yy, xx = np.mgrid[0:H, 0:W] / S
    for seam in (345, 690, 1035):
        d = xx - seam
        image *= (1 - 0.8 * np.exp(-(d / 1.3) ** 2) + 0.5 * np.exp(-((d - 2.6) / 1.1) ** 2))[..., None]
        for y in range(18, 720, 36):
            bolt(image, seam - 11, y, 3, (0.3, 0.31, 0.33))
            bolt(image, seam + 13, y, 3, (0.3, 0.31, 0.33))
    d = yy - 384
    image *= (1 - 0.8 * np.exp(-(d / 1.3) ** 2) + 0.5 * np.exp(-((d - 2.6) / 1.1) ** 2))[..., None]
    return image


STEEL, IRON, COPPER, BRASS = (0.52, 0.55, 0.58), (0.27, 0.28, 0.30), (0.72, 0.38, 0.22), (0.68, 0.53, 0.24)
GREEN, RED = (0.16, 0.30, 0.24), (0.45, 0.09, 0.06)

image = plate()

# The back row, big and dark
tube(image, path([(-60, 610), (250, 610), (250, 250), (620, 250), (620, -60)], 70), 30, IRON, rust=0.75)
tube(image, path([(1340, 470), (900, 470), (900, 780)], 70), 34, IRON, rust=0.7)
tube(image, path([(780, -60), (780, 330), (1340, 330)], 60), 24, GREEN, metal=0.35, rust=0.45)
collar(image, 440, 250, True, 30, IRON)
collar(image, 1010, 470, True, 34, IRON)
collar(image, 780, 130, False, 24, GREEN)

# Wires behind the front pipes
for i, color in enumerate([(0.05, 0.05, 0.06), (0.45, 0.05, 0.04), (0.05, 0.05, 0.06), (0.55, 0.42, 0.05)]):
    k = i * 9
    tube(image, wire_path([(-20, 330 + k), (110, 372 + k * 1.2), (330, 420 + k * .6), (560, 380 + k * 1.3), (820, 425 + k * .7), (1060, 385 + k), (1300, 420 + k * 1.2)]), 3.6, color, metal=0.0, depth=6)

# The front row
tube(image, path([(-60, 130), (430, 130), (430, 540), (1340, 540)], 48), 17, STEEL, rust=0.25)
tube(image, path([(-60, 172), (388, 172), (388, 582), (1340, 582)], 48), 13, COPPER, rust=0.05)
tube(image, path([(90, 780), (90, -60)], 40), 20, STEEL, rust=0.35)
tube(image, path([(1150, -60), (1150, 200), (690, 200), (690, 780)], 46), 15, BRASS, rust=0.05)
tube(image, path([(1185, -60), (1185, 780)], 40), 9, COPPER)
for x, y, across, r, color in [(250, 130, True, 17, STEEL), (90, 420, False, 20, STEEL), (90, 40, False, 20, STEEL),
                               (820, 540, True, 17, STEEL), (690, 440, False, 15, BRASS), (920, 200, True, 15, BRASS),
                               (560, 582, True, 13, COPPER), (1080, 582, True, 13, COPPER), (430, 330, False, 17, STEEL)]:
    collar(image, x, y, across, r, color)

# Loose wires in front, and a braided hose
tube(image, wire_path([(180, -20), (200, 90), (160, 230), (215, 400), (180, 560), (230, 740)]), 8, (0.30, 0.31, 0.33), metal=0.6, stripes=5, depth=9)
bundle = [(0.50, 0.05, 0.04), (0.05, 0.14, 0.42), (0.06, 0.06, 0.07), (0.07, 0.30, 0.10), (0.60, 0.45, 0.06), (0.06, 0.06, 0.07)]
for i, color in enumerate(bundle):
    k = (i - 2.5) * 7
    w = rng.uniform(-9, 9, 5)
    tube(image, wire_path([(520 + k, -20), (505 + k, 110 + w[0]), (545 + k + w[1], 270), (530 + k, 400), (560 + k + w[2], 560), (525 + k + w[3], 740)]), 3.4, color, metal=0.0, depth=6)
for i, color in enumerate(bundle[:4]):
    k = (i - 1.5) * 7
    w = rng.uniform(-10, 10, 4)
    tube(image, wire_path([(1300, 60 + k), (1090 + w[0], 90 + k), (1000 + k, 260 + w[1]), (1035 + k + w[2], 480), (985 + k, 740)]), 3.4, color, metal=0.0, depth=6)
# Ties that hold the bundles together
for a, b in [((482, 112), (529, 108)), ((509, 400), (551, 400)), ((984, 372), (1046, 368))]:
    tube(image, np.array([a, b], float), 3, (0.12, 0.12, 0.13), metal=0.1, depth=3)

image = 1 - np.exp(-1.25 * np.clip(image, 0, None))     # soft highlights
image = np.clip(image * 1.25, 0, 1) ** (1 / 1.5)
Image.fromarray((image * 255 + rng.uniform(0, 1, image.shape)).clip(0, 255).astype(np.uint8)).save(out, quality=88, optimize=True)
