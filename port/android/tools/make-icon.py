#!/usr/bin/env python3
"""Builds the launcher icons from icon/ic_launcher.png.

The source is a square image supplied by the project owner. This script only
scales it and cuts the shapes Android wants, so the art itself is replaced by
dropping a new icon/ic_launcher.png and re-running:

    python3 tools/make-icon.py

It writes res/mipmap-*/ic_launcher.png and ic_launcher_round.png (legacy,
rounded and circular) and ic_launcher_foreground.png (the adaptive layer).
Needs Python 3, numpy and ffmpeg (used only to decode the source PNG).
"""
import os
import struct
import subprocess
import zlib

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "..", "icon", "ic_launcher.png")
RES = os.path.join(HERE, "..", "app", "src", "main", "res")

LEGACY = {"mdpi": 48, "hdpi": 72, "xhdpi": 96, "xxhdpi": 144, "xxxhdpi": 192}
ADAPTIVE = {"mdpi": 108, "hdpi": 162, "xhdpi": 216, "xxhdpi": 324, "xxxhdpi": 432}


def decode_png(path):
    """Decode an 8-bit RGB/RGBA PNG through ffmpeg into a numpy array."""
    probe = subprocess.run(
        ["ffmpeg", "-v", "error", "-i", path, "-f", "rawvideo", "-pix_fmt", "rgb24", "-"],
        check=True, capture_output=True)
    data = np.frombuffer(probe.stdout, np.uint8)
    # ffmpeg keeps the aspect ratio; the source is square, so the height is the
    # side. Recover it from the byte count only if it is not square.
    side = int(round(len(data) / 3) ** 0.5)
    if side * side * 3 == len(data):
        return data.reshape(side, side, 3)
    # not square: ask ffmpeg for the size
    info = subprocess.run(
        ["ffprobe", "-v", "error", "-select_streams", "v:0",
         "-show_entries", "stream=width,height", "-of", "csv=p=0", path],
        check=True, capture_output=True, text=True).stdout.strip().split(",")
    w, h = int(info[0]), int(info[1])
    return data.reshape(h, w, 3)


def resize(img, size):
    """Bilinear resize, good enough for an icon."""
    h, w = img.shape[:2]
    if (h, w) == (size, size):
        return img.copy()
    ys = (np.arange(size) + 0.5) * h / size - 0.5
    xs = (np.arange(size) + 0.5) * w / size - 0.5
    y0 = np.clip(np.floor(ys).astype(int), 0, h - 1)
    y1 = np.clip(y0 + 1, 0, h - 1)
    x0 = np.clip(np.floor(xs).astype(int), 0, w - 1)
    x1 = np.clip(x0 + 1, 0, w - 1)
    fy = np.clip(ys - y0, 0, 1)[:, None, None]
    fx = np.clip(xs - x0, 0, 1)[None, :, None]
    top = img[y0][:, x0] * (1 - fx) + img[y0][:, x1] * fx
    bot = img[y1][:, x0] * (1 - fx) + img[y1][:, x1] * fx
    return (top * (1 - fy) + bot * fy).round().astype(np.uint8)


def write_png(path, rgb, alpha=None):
    """A minimal PNG writer: 8-bit RGB or RGBA, filter 0 on every scanline."""
    h, w = rgb.shape[:2]
    if alpha is None:
        raw = b"".join(b"\x00" + rgb[y].tobytes() for y in range(h))
        colour_type = 2
    else:
        raw = b"".join(
            b"\x00" + np.concatenate([rgb[y], alpha[y][:, None]], axis=1).tobytes()
            for y in range(h))
        colour_type = 6

    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data
                + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF))

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, colour_type, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9))
    png += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def rounded_alpha(size, radius_ratio=0.19):
    r = size * radius_ratio
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32) + 0.5
    p = np.abs(np.stack([xx, yy], axis=-1) - size / 2) - (size / 2 - r)
    q = np.maximum(p, 0)
    dist = np.sqrt((q ** 2).sum(axis=-1)) + np.minimum(np.maximum(p[..., 0], p[..., 1]), 0) - r
    # a one-pixel feather keeps the corners from looking stepped
    return (np.clip(0.5 - dist, 0, 1) * 255).astype(np.uint8)


def circle_alpha(size):
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32) + 0.5
    d = np.sqrt((xx - size / 2) ** 2 + (yy - size / 2) ** 2)
    return (np.clip(size / 2 - d + 0.5, 0, 1) * 255).astype(np.uint8)


def main():
    master = decode_png(SOURCE)
    for density, px in LEGACY.items():
        folder = os.path.join(RES, "mipmap-" + density)
        os.makedirs(folder, exist_ok=True)
        art = resize(master, px)
        write_png(os.path.join(folder, "ic_launcher.png"), art, rounded_alpha(px))
        write_png(os.path.join(folder, "ic_launcher_round.png"), art, circle_alpha(px))
    for density, px in ADAPTIVE.items():
        folder = os.path.join(RES, "mipmap-" + density)
        os.makedirs(folder, exist_ok=True)
        write_png(os.path.join(folder, "ic_launcher_foreground.png"), resize(master, px))
    print("wrote launcher icons from", os.path.abspath(SOURCE))


if __name__ == "__main__":
    main()
