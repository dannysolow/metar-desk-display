#!/usr/bin/env python3
"""Draws the rooster pilot for the quote screen and writes him as an LVGL image.

    python3 tools/gen_rooster.py [preview.png]

Writes components/ui/rooster_img.c (320x424 RGB565, about 270 KB of flash).
Needs Pillow and numpy. First Officer Nugget is an original character: a round,
cream-colored rooster with a navy tail, a leather helmet and too much confidence.
"""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

from gen_splash import to_rgb565

W, H = 320, 424
SS = 4

CREAM, SHADE = (250, 238, 214), (228, 205, 170)
NAVY, NAVY_HI = (38, 58, 112), (66, 94, 160)
RED, RED_DK = (214, 60, 62), (170, 40, 50)
BEAK, BEAK_DK = (246, 176, 60), (214, 138, 38)
LEATHER, LEATHER_DK = (128, 78, 46), (94, 55, 32)
INK = (30, 26, 34)


def s(v):
    return int(round(v * SS))


class Pen:
    def __init__(self, img):
        self.d = ImageDraw.Draw(img)

    def oval(self, cx, cy, rx, ry, fill):
        self.d.ellipse([s(cx - rx), s(cy - ry), s(cx + rx), s(cy + ry)], fill=fill)

    def poly(self, pts, fill):
        self.d.polygon([(s(x), s(y)) for x, y in pts], fill=fill)

    def blob(self, pts, fill):
        """Closed smooth curve through the points (Catmull-Rom)."""
        out, n = [], len(pts)
        for i in range(n):
            p0, p1, p2, p3 = (pts[(i + k) % n] for k in (-1, 0, 1, 2))
            for j in range(16):
                t = j / 16
                out.append(tuple(
                    0.5 * (2 * p1[k] + (p2[k] - p0[k]) * t
                           + (2 * p0[k] - 5 * p1[k] + 4 * p2[k] - p3[k]) * t * t
                           + (3 * p1[k] - p0[k] - 3 * p2[k] + p3[k]) * t ** 3) for k in (0, 1)))
        self.poly(out, fill)

    def line(self, pts, fill, w):
        self.d.line([(s(x), s(y)) for x, y in pts], fill=fill, width=s(w), joint="curve")
        for x, y in (pts[0], pts[-1]):
            self.oval(x, y, w / 2, w / 2, fill)

    def arc(self, cx, cy, rx, ry, a0, a1, fill, w):
        pts = [(cx + rx * math.cos(math.radians(a)), cy + ry * math.sin(math.radians(a)))
               for a in np.linspace(a0, a1, 40)]
        self.line(pts, fill, w)


def background():
    y = np.linspace(0, 1, H * SS)[:, None, None]
    top, low = np.array([30, 78, 140]), np.array([142, 198, 226])
    a = np.broadcast_to(top + (low - top) * y, (H * SS, W * SS, 3))
    img = Image.fromarray(a.astype(np.uint8))
    p = Pen(img)
    for cx, cy, k in ((52, 92, 1.0), (276, 150, 0.8), (36, 262, 0.7)):
        for dx, dy, r in ((-26, 5, 15), (-6, -5, 21), (18, 1, 17), (34, 7, 11)):
            p.oval(cx + dx * k, cy + dy * k, r * k, r * k, (226, 240, 248))
    return img


def tail(p):
    for tip, mid, col in (((18, 176), (40, 252), NAVY), ((42, 146), (62, 236), NAVY_HI),
                          ((76, 150), (84, 240), NAVY)):
        p.blob([(118, 344), (mid[0] - 12, mid[1] + 14), tip, (tip[0] + 24, tip[1] - 4),
                (mid[0] + 26, mid[1]), (132, 306)], col)


def scarf(p):
    # Tails stream back to the left, in the slipstream.
    p.blob([(116, 252), (74, 236), (40, 254), (8, 238), (14, 262), (44, 278), (80, 262), (118, 278)], (232, 186, 62))
    p.blob([(120, 262), (86, 270), (58, 292), (26, 288), (36, 308), (66, 312), (96, 290), (126, 284)], (206, 156, 42))


def body(p):
    p.blob([(98, 300), (120, 236), (176, 214), (228, 242), (250, 312), (236, 400), (170, 430), (104, 396)], SHADE)
    p.blob([(106, 300), (126, 240), (178, 218), (226, 244), (246, 308), (228, 384), (172, 412), (116, 384)], CREAM)


def head(p):
    # Comb pokes out through a hole in the helmet.
    for cx, cy, r in ((142, 62, 15), (166, 46, 19), (194, 58, 15)):
        p.oval(cx, cy, r, r + 5, RED)
    p.blob([(108, 156), (116, 100), (168, 74), (218, 98), (232, 156), (212, 214), (166, 232), (122, 212)], CREAM)
    # Leather helmet with ear flap.
    p.blob([(100, 150), (110, 96), (168, 66), (222, 92), (232, 124), (180, 114), (146, 128),
            (144, 176), (138, 214), (112, 206)], LEATHER)
    p.arc(170, 146, 56, 72, 200, 300, LEATHER_DK, 3)
    p.oval(124, 172, 15, 18, LEATHER_DK)
    p.oval(124, 172, 9, 11, LEATHER)
    # Goggles pushed up on the forehead.
    p.line([(106, 122), (232, 104)], INK, 9)
    for cx, cy in ((166, 104), (212, 100)):
        p.oval(cx, cy, 23, 19, (196, 160, 84))
        p.oval(cx, cy, 17, 13, (92, 150, 178))
        p.line([(cx - 8, cy + 4), (cx + 2, cy - 7)], (206, 232, 240), 4)
    # Wattles, then beak in a lopsided grin.
    p.oval(202, 212, 11, 20, RED)
    p.oval(220, 208, 10, 17, RED_DK)
    p.blob([(196, 186), (232, 188), (256, 192), (228, 206), (200, 202)], BEAK_DK)
    p.blob([(192, 172), (214, 158), (244, 170), (268, 188), (232, 191), (196, 192)], BEAK)
    p.oval(222, 173, 2.5, 2, BEAK_DK)
    p.line([(196, 190), (190, 184)], INK, 3)
    # Small, half-shut eyes: supremely sure of himself.
    for cx, brow in ((178, -3), (220, 3)):
        p.oval(cx, 146, 11, 10, (255, 255, 255))
        p.oval(cx + 3, 148, 5, 5.5, INK)
        p.poly([(cx - 13, 134), (cx + 13, 134), (cx + 12, 145), (cx - 12, 145)], CREAM)
        p.line([(cx - 11, 145), (cx + 11, 145)], INK, 3)


def wrap_and_wing(p):
    p.blob([(112, 236), (166, 250), (222, 230), (232, 250), (170, 276), (110, 262)], (240, 198, 78))
    p.arc(170, 228, 50, 30, 40, 140, (206, 156, 42), 3)
    # Wing raised in a salute that misses the helmet.
    p.blob([(222, 300), (258, 282), (278, 232), (270, 190), (288, 176), (300, 196), (312, 200),
            (308, 250), (286, 310), (246, 344)], SHADE)
    p.blob([(226, 300), (260, 286), (282, 236), (276, 196), (288, 182), (298, 202), (304, 246),
            (280, 304), (246, 334)], CREAM)
    # Three feathers for fingers.
    for x, y, tx, ty in ((276, 206, 262, 176), (288, 200, 286, 162), (298, 206, 308, 174)):
        p.line([(x, y), (tx, ty)], SHADE, 17)
        p.line([(x, y), (tx, ty)], CREAM, 12)


def cockpit(p):
    p.blob([(-40, 390), (40, 352), (170, 342), (300, 352), (370, 392), (360, 470), (-40, 470)], (176, 44, 46))
    p.arc(170, 366, 128, 15, 180, 360, LEATHER_DK, 11)
    p.line([(-4, 394), (324, 394)], (246, 236, 214), 7)
    for x in range(20, 320, 28):
        p.oval(x, 412, 2.2, 2.2, (120, 26, 32))


def compose():
    img = background()
    p = Pen(img)
    for part in (tail, scarf, body, head, wrap_and_wing, cockpit):
        part(p)
    return img.resize((W, H), Image.LANCZOS)


def write_c(px, path):
    data = px.astype("<u2").tobytes()
    rows = ["    " + ",".join("0x%02x" % v for v in data[i:i + 24]) + ","
            for i in range(0, len(data), 24)]
    path.write_text(
        "/* Generated by tools/gen_rooster.py. Do not edit. */\n"
        "#include \"lvgl.h\"\n\n"
        "static const uint8_t rooster_px[] = {\n" + "\n".join(rows) + "\n};\n\n"
        "const lv_image_dsc_t rooster_img = {\n"
        "    .header = { .magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565,\n"
        "                .w = %d, .h = %d, .stride = %d },\n"
        "    .data_size = sizeof(rooster_px),\n"
        "    .data = rooster_px,\n"
        "};\n" % (W, H, W * 2))


def rgb565(img):
    # gen_splash's converter works on full 800x480 frames.
    full = Image.new("RGB", (800, 480))
    full.paste(img, (0, 0))
    return np.ascontiguousarray(to_rgb565(full)[:H, :W])


if __name__ == "__main__":
    art = compose()
    root = Path(__file__).resolve().parent.parent
    write_c(rgb565(art), root / "components/ui/rooster_img.c")
    if len(sys.argv) > 1:
        art.save(sys.argv[1])
