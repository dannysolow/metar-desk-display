#!/usr/bin/env python3
"""Draws the welcome splash illustration and writes it as an LVGL image.

    python3 tools/gen_splash.py [preview.png]

Writes components/ui/splash_img.c (800x480 RGB565, about 750 KB of flash).
Needs Pillow and numpy. The text is drawn by the firmware on top of this picture,
so the pilot's name can change without regenerating it.
"""
import math
import random
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

W, H = 800, 480
SS = 3                      # supersampling for smooth edges
HORIZON = 352               # y of the distant ridge line
SUN = (590, 350)

def lerp(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))

def sky():
    # Night blue at the top to a warm dawn glow at the horizon.
    stops = [(0.00, (8, 12, 30)), (0.40, (20, 30, 66)), (0.66, (78, 62, 110)),
             (0.82, (196, 104, 96)), (0.93, (246, 160, 92)), (1.00, (255, 206, 132))]
    img = np.zeros((H, W, 3), np.float32)
    for y in range(H):
        t = min(y / HORIZON, 1.0)
        for (t0, c0), (t1, c1) in zip(stops, stops[1:]):
            if t0 <= t <= t1:
                img[y, :] = lerp(c0, c1, (t - t0) / (t1 - t0))
                break
    # Warm glow around the rising sun.
    yy, xx = np.mgrid[0:H, 0:W]
    d = np.hypot((xx - SUN[0]) / 1.6, yy - SUN[1])
    glow = np.exp(-(d / 150.0) ** 2)[..., None]
    img = img * (1 - 0.55 * glow) + np.array([255, 196, 120]) * 0.55 * glow
    return Image.fromarray(np.clip(img, 0, 255).astype(np.uint8))

def stars(img):
    rnd = random.Random(25)
    d = ImageDraw.Draw(img)
    for _ in range(140):
        x, y = rnd.randrange(W), rnd.randrange(int(HORIZON * 0.55))
        fade = 1 - y / (HORIZON * 0.55)
        b = int(110 + 145 * fade * rnd.random())
        r = 1.6 if rnd.random() < 0.08 else 0.8
        d.ellipse([x - r, y - r, x + r, y + r], fill=(b, b, min(255, b + 20)))

def big_layer():
    return Image.new("RGBA", (W * SS, H * SS), (0, 0, 0, 0))

def ridge(seed, base, amp, freqs):
    rnd = random.Random(seed)
    phases = [rnd.random() * 6.28 for _ in freqs]
    pts = []
    for x in range(0, W * SS + SS, SS):
        X = x / SS
        y = base
        for (f, a), p in zip(freqs, phases):
            y -= amp * a * math.sin(X / W * f * 6.283 + p)
        pts.append((x, y * SS))
    return pts + [(W * SS, H * SS), (0, H * SS)]

def plane(cx, cy, scale, angle_deg):
    """Side view of a high-wing trainer, nose to the right, climbing."""
    a = math.radians(-angle_deg)
    ca, sa = math.cos(a), math.sin(a)
    def tf(pts):
        out = []
        for x, y in pts:
            x, y = (x - 50) * scale, y * scale
            out.append(((cx + x * ca - y * sa) * SS, (cy + x * sa + y * ca) * SS))
        return out
    parts = []
    parts.append(tf([(4, -1), (20, -4), (58, -7), (64, -12), (88, -12), (95, -7),
                     (101, -4), (103, 0), (101, 4), (94, 7), (66, 8), (40, 5), (16, 2), (4, 1)]))
    parts.append(tf([(0, -24), (9, -24), (26, -5), (6, -2)]))           # fin
    parts.append(tf([(-3, -1), (20, -2.5), (22, 0), (20, 1.5), (-3, 1)]))  # stabilizer
    parts.append(tf([(56, -13.5), (86, -14), (90, -12.2), (86, -11), (56, -11.5)]))  # wing
    lines = [(tf([(64, 5), (76, -11)]), 1.6), (tf([(72, 7), (68, 17)]), 1.8),
             (tf([(95, 5), (96, 15)]), 1.6)]
    wheels = [(tf([(68, 18)])[0], 3.6), (tf([(96, 16.5)])[0], 2.8)]
    prop = tf([(104, -16), (106, -16), (106, 18), (104, 18)])
    return parts, lines, wheels, prop

def foreground():
    lay = big_layer()
    d = ImageDraw.Draw(lay)
    # Distant ridge, then nearer hills; colors pick up the dawn light.
    d.polygon(ridge(3, HORIZON, 14, [(2.0, 0.6), (5.0, 0.3), (11, 0.15)]), fill=(70, 52, 92, 255))
    d.polygon(ridge(8, HORIZON + 26, 16, [(1.4, 0.7), (4.0, 0.3), (9, 0.12)]), fill=(38, 32, 62, 255))
    d.polygon(ridge(13, HORIZON + 58, 10, [(1.0, 0.8), (3.0, 0.2)]), fill=(18, 18, 36, 255))
    # Runway in perspective, vanishing towards the sun's side.
    vx, vy = 470, HORIZON + 48
    top_w, bot_w = 14, 520
    bx = 300
    def rw(t, side):  # t 0 = far end, 1 = near edge (bottom of screen)
        y = vy + (H + 10 - vy) * t
        x = vx + (bx - vx) * t + side * (top_w + (bot_w - top_w) * t) / 2
        return x * SS, y * SS
    d.polygon([rw(0, -1), rw(0, 1), rw(1, 1), rw(1, -1)], fill=(44, 44, 56, 255))
    # Centerline dashes, closer = longer.
    t = 0.02
    while t < 1:
        t2 = t + 0.035 + 0.09 * t
        w = (1.2 + 6 * t) * SS
        a, b = rw(t, 0), rw(min(t2, 1), 0)
        d.line([a, b], fill=(214, 206, 190, 255), width=int(w))
        t = t2 + 0.03 + 0.08 * t
    # Edge lights: warm dots along both sides.
    for i in range(14):
        tt = (i / 13) ** 1.6
        for side in (-1, 1):
            x, y = rw(tt, side * 1.08)
            r = (1.2 + 5 * tt) * SS
            d.ellipse([x - r, y - r, x + r, y + r], fill=(255, 214, 140, 255))
    # Threshold bars at the near end.
    for k in range(-4, 5):
        if k == 0:
            continue
        s = k / 5.2
        a, b = rw(0.90, s), rw(0.97, s)
        d.line([a, b], fill=(214, 206, 190, 255), width=int(8 * SS))
    return lay

def plane_layer():
    lay = big_layer()
    d = ImageDraw.Draw(lay)
    col = (16, 16, 30, 255)
    parts, lines, wheels, prop = plane(612, 236, 2.1, 12)
    for p in parts:
        d.polygon(p, fill=col)
    for pts, w in lines:
        d.line(pts, fill=col, width=int(w * 2.1 * SS))
    for (x, y), r in wheels:
        r *= 2.1 * SS
        d.ellipse([x - r, y - r, x + r, y + r], fill=col)
    d.polygon(prop, fill=(16, 16, 30, 110))
    return lay

def light_glow(img):
    # Soft halos around the runway lights and the sun.
    halo = Image.new("RGB", (W // 4, H // 4), (0, 0, 0))
    hd = ImageDraw.Draw(halo)
    hd.ellipse([(SUN[0] - 30) / 4, (SUN[1] - 30) / 4, (SUN[0] + 30) / 4, (SUN[1] + 30) / 4],
               fill=(255, 220, 160))
    halo = halo.filter(ImageFilter.GaussianBlur(4)).resize((W, H), Image.BILINEAR)
    a = np.asarray(img, np.float32) + np.asarray(halo, np.float32) * 0.6
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))

def sun_disc():
    lay = big_layer()
    d = ImageDraw.Draw(lay)
    r = 34 * SS
    x, y = SUN[0] * SS, SUN[1] * SS
    d.ellipse([x - r, y - r, x + r, y + r], fill=(255, 236, 196, 255))
    return lay

def compose():
    img = sky()
    stars(img)
    img = light_glow(img)
    img = img.convert("RGBA")
    for lay in (sun_disc(), foreground(), plane_layer()):
        img.alpha_composite(lay.resize((W, H), Image.LANCZOS))
    return img.convert("RGB")

def to_rgb565(img):
    # Ordered dithering hides banding in the sky gradient.
    a = np.asarray(img, np.float32)
    bayer = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]], np.float32) / 16 - 0.5
    m = np.tile(bayer, (H // 4 + 1, W // 4 + 1))[:H, :W]
    r = np.clip(np.round(a[..., 0] / 255 * 31 + m), 0, 31).astype(np.uint16)
    g = np.clip(np.round(a[..., 1] / 255 * 63 + m), 0, 63).astype(np.uint16)
    b = np.clip(np.round(a[..., 2] / 255 * 31 + m), 0, 31).astype(np.uint16)
    return (r << 11) | (g << 5) | b

def write_c(px, path):
    data = px.astype("<u2").tobytes()
    lines = []
    for i in range(0, len(data), 24):
        lines.append("    " + ",".join("0x%02x" % v for v in data[i:i + 24]) + ",")
    path.write_text(
        "/* Generated by tools/gen_splash.py. Do not edit. */\n"
        "#include \"lvgl.h\"\n\n"
        "static const uint8_t splash_px[] = {\n" + "\n".join(lines) + "\n};\n\n"
        "const lv_image_dsc_t splash_img = {\n"
        "    .header = { .magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565,\n"
        "                .w = %d, .h = %d, .stride = %d },\n"
        "    .data_size = sizeof(splash_px),\n"
        "    .data = splash_px,\n"
        "};\n" % (W, H, W * 2))

if __name__ == "__main__":
    img = compose()
    root = Path(__file__).resolve().parent.parent
    write_c(to_rgb565(img), root / "components/ui/splash_img.c")
    if len(sys.argv) > 1:
        img.save(sys.argv[1])
