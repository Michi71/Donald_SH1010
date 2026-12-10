#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Michi71
"""Draws the plug-in's icon: assets/icon/donald_sh1010_icon.png (1024 x 1024) and the same as an SVG.

A sawtooth that turns into a square wave, the instrument's two waveforms, in the red of the panel's
lamps over the name. Run from the repository's root: python3 tools/icon/make_icon.py
"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "assets" / "icon"
FONT = ROOT / "assets" / "fonts" / "RobotoCondensed-Bold.ttf"
SIZE, SCALE = 1024, 4  # drawn four times as large, then reduced
BOX, RADIUS = (100, 100, 924, 924), 186
TOP, BOTTOM = (38, 40, 46), (20, 21, 25)
RED, AMBER, PAPER, GREY = (255, 84, 56), (255, 176, 72), (236, 234, 228), (150, 152, 150)
STROKE = 30
TEXT, TEXT_SIZE, TEXT_Y = "SH-1010", 190, 668

# The wave: two teeth of a sawtooth, then two periods of a square.
LEFT, RIGHT, HIGH, LOW = 212, 812, 300, 500
PERIOD = (RIGHT - LEFT) / 4
POINTS = [(LEFT, LOW)]
for tooth in range(2):
    x = LEFT + (tooth + 1) * PERIOD
    POINTS += [(x, HIGH), (x, LOW)]
for period in range(2):
    x = LEFT + (2 + period) * PERIOD
    POINTS += [(x, HIGH), (x + PERIOD / 2, HIGH), (x + PERIOD / 2, LOW), (x + PERIOD, LOW)]
POINTS = [POINTS[0]] + [p for i, p in enumerate(POINTS[1:]) if p != POINTS[i]]


def mix(a, b, t):
    return tuple(round(a[i] + (b[i] - a[i]) * t) for i in range(3))


def png():
    n = SIZE * SCALE
    s = lambda v: round(v * SCALE)
    shape = Image.new("L", (n, n), 0)
    ImageDraw.Draw(shape).rounded_rectangle([s(v) for v in BOX], s(RADIUS), fill=255)
    back = Image.new("RGB", (1, n))
    for y in range(n):
        back.putpixel((0, y), mix(TOP, BOTTOM, min(1.0, max(0.0, (y / SCALE - BOX[1]) / (BOX[3] - BOX[1])))))
    icon = back.resize((n, n)).convert("RGBA")

    line = Image.new("L", (n, n), 0)
    pen = ImageDraw.Draw(line)
    pen.line([(s(x), s(y)) for x, y in POINTS], fill=255, width=s(STROKE), joint="curve")
    for x, y in (POINTS[0], POINTS[-1]):
        pen.ellipse([s(x - STROKE / 2), s(y - STROKE / 2), s(x + STROKE / 2), s(y + STROKE / 2)], fill=255)
    colour = Image.new("RGB", (n, 1))
    for x in range(n):
        colour.putpixel((x, 0), mix(RED, AMBER, min(1.0, max(0.0, (x / SCALE - LEFT) / (RIGHT - LEFT)))))
    colour = colour.resize((n, n)).convert("RGBA")
    glow = line.filter(ImageFilter.GaussianBlur(s(22))).point(lambda v: round(v * 0.55))
    icon.paste(colour, (0, 0), glow)
    icon.paste(colour, (0, 0), line)

    pen = ImageDraw.Draw(icon)
    font = ImageFont.truetype(str(FONT), s(TEXT_SIZE))
    pen.text((s(SIZE / 2), s(TEXT_Y)), TEXT, font=font, fill=PAPER + (255,), anchor="ms")
    for x0, x1, fill in ((412, 502, RED), (522, 612, GREY)):
        pen.rounded_rectangle([s(x0), s(742), s(x1), s(754)], s(6), fill=fill + (255,))

    icon.putalpha(shape)
    icon.resize((SIZE, SIZE), Image.LANCZOS).save(OUT / "donald_sh1010_icon.png", optimize=True)


def svg():
    rgb = lambda c: "#%02x%02x%02x" % c
    path = "M" + " L".join(f"{x:g} {y:g}" for x, y in POINTS)
    (OUT / "donald_sh1010_icon.svg").write_text(f"""<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {SIZE} {SIZE}">
  <defs>
    <linearGradient id="back" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="{rgb(TOP)}"/><stop offset="1" stop-color="{rgb(BOTTOM)}"/></linearGradient>
    <linearGradient id="wave" gradientUnits="userSpaceOnUse" x1="{LEFT}" y1="0" x2="{RIGHT}" y2="0"><stop offset="0" stop-color="{rgb(RED)}"/><stop offset="1" stop-color="{rgb(AMBER)}"/></linearGradient>
    <filter id="glow" x="-20%" y="-40%" width="140%" height="180%"><feGaussianBlur stdDeviation="22"/></filter>
  </defs>
  <rect x="{BOX[0]}" y="{BOX[1]}" width="{BOX[2] - BOX[0]}" height="{BOX[3] - BOX[1]}" rx="{RADIUS}" fill="url(#back)"/>
  <path d="{path}" fill="none" stroke="url(#wave)" stroke-width="{STROKE}" stroke-linecap="round" stroke-linejoin="round" opacity="0.55" filter="url(#glow)"/>
  <path d="{path}" fill="none" stroke="url(#wave)" stroke-width="{STROKE}" stroke-linecap="round" stroke-linejoin="round"/>
  <text x="{SIZE / 2:g}" y="{TEXT_Y}" text-anchor="middle" font-family="Roboto Condensed, sans-serif" font-weight="700" font-size="{TEXT_SIZE}" fill="{rgb(PAPER)}">{TEXT}</text>
  <rect x="412" y="742" width="90" height="12" rx="6" fill="{rgb(RED)}"/>
  <rect x="522" y="742" width="90" height="12" rx="6" fill="{rgb(GREY)}"/>
</svg>
""")


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    png()
    svg()
