#!/usr/bin/env python3
"""Sketch-O-Tron — generates the image regression set (section 23).

Nine deterministic synthetic images, one per category the specification
names. They are synthetic on purpose: no third-party pictures, no licence
questions, and anyone can regenerate them. The PNGs are committed; this
script documents how they were made (Pillow, fixed seed).

    python3 tests/image_regression/make_images.py
"""
import math
import os
import random

from PIL import Image, ImageDraw, ImageFilter

W, H = 400, 286
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "images")


def gradient(top, bottom):
    img = Image.new("L", (W, H))
    px = img.load()
    for y in range(H):
        v = int(top + (bottom - top) * y / (H - 1))
        for x in range(W):
            px[x, y] = v
    return img


def portrait():
    img = gradient(205, 160)
    d = ImageDraw.Draw(img)
    d.ellipse((60, 215, 340, 420), fill=70)                      # shoulders
    d.rectangle((172, 190, 228, 240), fill=150)                  # neck
    d.ellipse((125, 40, 275, 225), fill=185)                     # head
    d.pieslice((115, 25, 285, 170), 180, 360, fill=40)           # hair
    d.ellipse((150, 110, 182, 126), fill=235)
    d.ellipse((218, 110, 250, 126), fill=235)
    d.ellipse((161, 112, 173, 124), fill=20)
    d.ellipse((229, 112, 241, 124), fill=20)
    d.line((200, 125, 192, 160, 206, 162), fill=110, width=3)    # nose
    d.arc((172, 160, 228, 196), 20, 160, fill=60, width=4)       # mouth
    d.arc((146, 96, 186, 116), 200, 340, fill=50, width=3)       # brows
    d.arc((214, 96, 254, 116), 200, 340, fill=50, width=3)
    # soft side lighting
    shade = Image.new("L", (W, H), 0)
    ImageDraw.Draw(shade).ellipse((200, 30, 300, 240), fill=70)
    shade = shade.filter(ImageFilter.GaussianBlur(18))
    img = Image.composite(Image.new("L", (W, H), 90), img, shade)
    return img.filter(ImageFilter.GaussianBlur(1.2))


def landscape():
    img = gradient(235, 190)
    d = ImageDraw.Draw(img)
    d.ellipse((290, 35, 340, 85), fill=255)                      # sun
    for i, (base, amp, tone) in enumerate(((150, 45, 150), (175, 35, 110), (200, 25, 75))):
        pts = [(0, H)]
        for x in range(0, W + 1, 4):
            y = base - amp * (0.55 * math.sin(x * (0.018 + 0.007 * i) + i * 2.1) + 0.45 * math.sin(x * 0.047 + i))
            pts.append((x, y))
        pts.append((W, H))
        d.polygon(pts, fill=tone)
    d.rectangle((0, 235, W, H), fill=175)                        # lake
    for x in range(20, W, 46):                                   # trees
        d.polygon(((x, 236), (x + 9, 200), (x + 18, 236)), fill=35)
    return img.filter(ImageFilter.GaussianBlur(0.8))


def photo_detail():
    rnd = random.Random(7)
    img = gradient(120, 170)
    d = ImageDraw.Draw(img)
    for _ in range(260):
        x, y, r = rnd.randrange(W), rnd.randrange(H), rnd.randrange(4, 34)
        tone = rnd.randrange(20, 240)
        if rnd.random() < 0.5:
            d.ellipse((x - r, y - r, x + r, y + r), fill=tone)
        else:
            d.rectangle((x - r, y - r // 2, x + r, y + r // 2), fill=tone)
    img = img.filter(ImageFilter.GaussianBlur(1.0))
    px = img.load()
    for y in range(H):                                           # sensor-like noise
        for x in range(W):
            px[x, y] = max(0, min(255, px[x, y] + rnd.randrange(-14, 15)))
    return img


def logo():
    img = Image.new("L", (W, H), 255)
    d = ImageDraw.Draw(img)
    d.rounded_rectangle((40, 40, 360, 246), radius=30, fill=0)
    d.rounded_rectangle((70, 66, 330, 190), radius=10, fill=255)
    d.ellipse((75, 200, 115, 240), fill=255)
    d.ellipse((285, 200, 325, 240), fill=255)
    d.polygon(((110, 170), (160, 110), (200, 150), (250, 90), (300, 170)), fill=0)
    return img


def line_drawing():
    img = Image.new("L", (W, H), 255)
    d = ImageDraw.Draw(img)
    d.line((40, 230, 360, 230), fill=0, width=2)                 # ground
    d.rectangle((110, 140, 230, 230), outline=0, width=2)        # house
    d.line((100, 140, 170, 80, 240, 140), fill=0, width=2)
    d.rectangle((155, 180, 185, 230), outline=0, width=2)
    d.rectangle((125, 155, 150, 178), outline=0, width=2)
    d.rectangle((195, 155, 220, 178), outline=0, width=2)
    d.line((290, 230, 290, 150), fill=0, width=3)                # tree
    d.ellipse((255, 85, 325, 160), outline=0, width=2)
    d.arc((30, 30, 90, 90), 0, 360, fill=0, width=2)             # sun
    for a in range(0, 360, 45):
        d.line((60 + 36 * math.cos(math.radians(a)), 60 + 36 * math.sin(math.radians(a)),
                60 + 50 * math.cos(math.radians(a)), 60 + 50 * math.sin(math.radians(a))), fill=0, width=2)
    return img


def geometric():
    img = Image.new("L", (W, H), 255)
    px = img.load()
    for y in range(H):
        for x in range(W):
            if x < W // 2:
                r = math.hypot(x - 100, y - 143)
                px[x, y] = 0 if int(r / 12) % 2 == 0 else 255     # concentric rings
            elif y < H // 2:
                px[x, y] = 0 if ((x // 20) + (y // 20)) % 2 == 0 else 255   # checkerboard
            else:
                px[x, y] = 0 if ((x + y) // 10) % 2 == 0 else 255          # diagonal stripes
    return img


def high_contrast():
    img = Image.new("L", (W, H), 255)
    d = ImageDraw.Draw(img)
    d.polygon(((0, H), (0, 200), (90, 120), (150, 190), (230, 70), (310, 180), (W, 130), (W, H)), fill=0)
    d.ellipse((300, 30, 350, 80), fill=0)
    d.polygon(((180, 286), (200, 150), (220, 286)), fill=255)
    return img


def low_contrast():
    img = gradient(128, 142)
    d = ImageDraw.Draw(img)
    d.ellipse((60, 60, 220, 220), fill=112)
    d.rectangle((210, 110, 350, 240), fill=150)
    d.polygon(((250, 40), (340, 90), (270, 120)), fill=120)
    return img.filter(ImageFilter.GaussianBlur(3))


def fine_texture():
    rnd = random.Random(11)
    img = Image.new("L", (W, H))
    px = img.load()
    for y in range(H):
        for x in range(W):
            weave = 128 + 70 * math.sin(x * 0.9) * math.sin(y * 0.9)
            px[x, y] = max(0, min(255, int(weave + rnd.randrange(-35, 36) - 40 * (y / H))))
    return img


def main():
    os.makedirs(OUT, exist_ok=True)
    images = {"portrait": portrait, "landscape": landscape, "photo_detail": photo_detail, "logo": logo, "line_drawing": line_drawing,
              "geometric": geometric, "high_contrast": high_contrast, "low_contrast": low_contrast, "fine_texture": fine_texture}
    for name, fn in images.items():
        fn().save(os.path.join(OUT, name + ".png"), optimize=True)
        print("wrote", name + ".png")


if __name__ == "__main__":
    main()
