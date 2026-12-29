#!/usr/bin/env python3
"""Draws the font sheet and the Vita home screen pictures. Run again after changing them: python3 make_assets.py FONT.ttf"""
import math
import sys
from PIL import Image, ImageDraw, ImageFont

FONT = sys.argv[1]
CHARS = [chr(c) for c in range(32, 127)]


def font(size, weight=600):
    f = ImageFont.truetype(FONT, size)
    try:
        axes = f.get_variation_axes()
        f.set_variation_by_axes([weight if b'eight' in a['name'] else min(max(size, a['minimum']), a['maximum']) if b'ptical' in a['name'] else a['default'] for a in axes])
    except OSError:
        pass
    return f


def sheet(size, name):
    f = font(size)
    up, down = f.getmetrics()
    h, w = up + down + 2, 512
    x = y = 0
    glyphs = []
    img = Image.new('RGBA', (w, 1024), (255, 255, 255, 0))
    mask = Image.new('L', img.size, 0)
    d = ImageDraw.Draw(mask)
    for c in CHARS:
        adv = math.ceil(f.getlength(c))
        if x + adv + 4 > w:
            x, y = 0, y + h
        d.text((x + 2, y), c, font=f, fill=255)
        glyphs.append((x, y, adv + 4, adv))
        x += adv + 5
    img.putalpha(mask)
    img.crop((0, 0, w, y + h)).save(f'assets/{name}.png')
    rows = ', '.join('{%d,%d,%d,%d}' % g for g in glyphs)
    return f'static const Glyph {name}_glyphs[] = {{{rows}}};\n#define {name.upper()}_H {h}\n'


def scene(w, h, plane=1.0):
    s = 3
    img = Image.new('RGB', (w * s, h * s))
    d = ImageDraw.Draw(img)
    for y in range(h * s):
        t = y / (h * s)
        d.line([(0, y), (w * s, y)], fill=tuple(int(a + (b - a) * t) for a, b in zip((38, 60, 130), (250, 160, 120))))
    d.ellipse([w * s * .68, h * s * .42, w * s * .68 + h * s * .3, h * s * .72], fill=(255, 226, 160))
    for base, amp, col in ((.80, .06, (92, 74, 128)), (.90, .04, (48, 44, 86))):
        d.polygon([(0, h * s)] + [(x, h * s * (base + amp * math.sin(x / (h * s) * 5 + base * 40))) for x in range(0, w * s + 9, 8)] + [(w * s, h * s)], fill=col)
    u = h * s * .0042 * plane
    cx, cy = w * s * .42, h * s * .46
    rx, ry = 26 * u, 60 * u
    ring = [cx + 40 * u - rx, cy - ry, cx + 40 * u + rx, cy + ry]
    d.arc(ring, 90, 270, fill=(214, 150, 30), width=max(1, int(9 * u)))
    P = lambda pts: [(cx + x * u, cy + y * u) for x, y in pts]
    d.polygon(P([(-52, -4), (-66, -30), (-52, -30), (-30, -6)]), fill=(226, 66, 58))
    d.polygon(P([(-58, -6), (20, -13), (50, -4), (58, 2), (44, 10), (-20, 12), (-58, 2)]), fill=(245, 245, 250))
    d.polygon(P([(14, -12), (22, -22), (34, -20), (44, -7)]), fill=(90, 190, 240))
    d.polygon(P([(12, 3), (-10, 3), (-34, 30), (-20, 30)]), fill=(226, 66, 58))
    d.arc(ring, 270, 90, fill=(255, 200, 60), width=max(1, int(9 * u)))
    return img.resize((w, h), Image.LANCZOS)


def save(img, name):
    # The Vita only accepts pictures with a palette here
    img.quantize(255, dither=Image.Dither.FLOYDSTEINBERG).save(f'sce_sys/{name}', optimize=True)


def title(img, size, y):
    d = ImageDraw.Draw(img)
    f = font(size, 700)
    x = (img.width - f.getlength('Ring Pilot')) / 2
    d.text((x, y + size * .05), 'Ring Pilot', font=f, fill=(30, 30, 70))
    d.text((x, y), 'Ring Pilot', font=f, fill=(255, 255, 255))
    return img


with open('src/font.h', 'w') as out:
    out.write('// Made by make_assets.py\n#pragma once\ntypedef struct { short x, y, w, advance; } Glyph;\n')
    out.write(sheet(26, 'small') + sheet(76, 'big'))
save(scene(128, 128, 1.25), 'icon0.png')
save(title(scene(960, 544), 96, 40), 'pic0.png')
save(title(scene(840, 500, .8), 84, 30), 'livearea/contents/bg.png')
save(scene(280, 158), 'livearea/contents/startup.png')
