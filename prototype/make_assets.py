# -*- coding: utf-8 -*-
"""Tạo asset hoa quả / bom (RGBA PNG) cho Kiếm Hoa."""
import math
import os
import random
import struct
import wave

from PIL import Image, ImageChops, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "assets")
os.makedirs(OUT, exist_ok=True)

S = 320  # canh bô, vẽ rồi scale về sau


def _clip(size, fn):
    layer = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    fn(ImageDraw.Draw(layer), size)
    mask = Image.new("L", (size, size), 0)
    ImageDraw.Draw(mask).ellipse([12, 12, size - 12, size - 12], fill=255)
    layer.putalpha(ImageChops.multiply(layer.getchannel("A"), mask))
    return layer


def sphere(base, lx=-0.42, ly=-0.5, spec=0.7, rim=0.32, size=S):
    """Cầu bóng có chiếu sáng từ góc trên trái."""
    r = size * 0.5 - 8
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    px = img.load()
    cx = cy = size / 2
    for y in range(size):
        for x in range(size):
            dx = (x - cx) / r
            dy = (y - cy) / r
            d = math.sqrt(dx * dx + dy * dy)
            if d > 1:
                continue
            lam = max(0.0, -(dx * lx + dy * ly))
            shade = 0.60 + 0.58 * min(1.0, lam * 1.7)
            shade *= 1.0 - rim * max(0.0, (d - 0.70) / 0.30) ** 2
            sd = math.sqrt((dx - lx) ** 2 + (dy - ly) ** 2)
            sp = spec * max(0.0, 1 - sd / 0.40) ** 2
            px[x, y] = (
                min(255, int(base[0] * shade + 255 * sp)),
                min(255, int(base[1] * shade + 255 * sp)),
                min(255, int(base[2] * shade + 255 * sp)),
                255,
            )
    return img


def with_shadow(fruit, offset=(9, 13), blur=10, alpha=130):
    """Bóng đổ mềm để quả nổi lên trên nền sáng/tối."""
    a = fruit.getchannel("A").resize(
        (fruit.width + offset[0] * 2, fruit.height + offset[1] * 2), Image.BICUBIC
    )
    shadow = Image.new("RGBA", fruit.size, (0, 0, 0, 0))
    shadow.paste((0, 0, 0, alpha), offset, a)
    shadow = shadow.filter(ImageFilter.GaussianBlur(blur))
    return Image.alpha_composite(shadow, fruit)


def save(img, name):
    img = img.convert("RGBA")
    img.thumbnail((256, 256), Image.LANCZOS)
    img.save(os.path.join(OUT, name), optimize=True)
    print("saved", name, img.size)


def watermelon():
    base = (47, 124, 58)
    img = sphere(base, rim=0.34)
    layer = _clip(S, lambda d, s: [
        d.arc([s * 0.5 - 260, 0, s * 0.5 - 60, s], 200, 340, fill=(28, 78, 40, 255), width=26),
        d.arc([s * 0.5 - 130, 0, s * 0.5 + 70, s], 200, 340, fill=(28, 78, 40, 255), width=26),
        d.arc([s * 0.5 - 20, 0, s * 0.5 + 200, s], 200, 340, fill=(28, 78, 40, 255), width=26),
    ])
    return with_shadow(Image.alpha_composite(img, layer))


def orange():
    img = sphere((242, 140, 40), spec=0.55, rim=0.4)
    rnd = random.Random(7)
    layer = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    for _ in range(900):
        x = rnd.uniform(40, S - 40)
        y = rnd.uniform(40, S - 40)
        if (x - S / 2) ** 2 + (y - S / 2) ** 2 > (S * 0.44) ** 2:
            continue
        r = rnd.uniform(1, 2.6)
        d.ellipse([x - r, y - r, x + r, y + r], fill=(190, 96, 24, rnd.randint(60, 140)))
    # cuốn nhỏ
    d.ellipse([S * 0.44, S * 0.10, S * 0.58, S * 0.22], fill=(58, 122, 66, 255))
    d.polygon([(S * 0.52, S * 0.14), (S * 0.66, S * 0.02), (S * 0.58, S * 0.20)], fill=(86, 150, 82, 255))
    return with_shadow(Image.alpha_composite(img, layer))


def lemon():
    img = sphere((240, 208, 62), spec=0.6, rim=0.38, lx=-0.4, ly=-0.45)
    layer = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    # nửa còn lại của quả (đầu chùm)
    d.ellipse([S * 0.10, S * 0.38, S * 0.30, S * 0.62], fill=(240, 208, 62, 255))
    d.ellipse([S * 0.70, S * 0.38, S * 0.90, S * 0.62], fill=(240, 208, 62, 255))
    d.ellipse([S * 0.10, S * 0.38, S * 0.30, S * 0.62], outline=(214, 178, 44, 255), width=6)
    d.ellipse([S * 0.70, S * 0.38, S * 0.90, S * 0.62], outline=(214, 178, 44, 255), width=6)
    d.ellipse([S * 0.44, S * 0.12, S * 0.58, S * 0.24], fill=(64, 126, 70, 255))
    d.polygon([(S * 0.52, S * 0.15), (S * 0.68, S * 0.03), (S * 0.58, S * 0.21)], fill=(92, 158, 92, 255))
    return with_shadow(Image.alpha_composite(img, layer))


def apple():
    img = sphere((214, 62, 56), spec=0.8, rim=0.3)
    layer = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    # lõi trên
    d.ellipse([S * 0.44, S * 0.30, S * 0.58, S * 0.44], fill=(150, 44, 44, 255))
    # cuống
    d.line([S * 0.5, S * 0.34, S * 0.52, S * 0.16], fill=(112, 74, 44, 255), width=12, joint="curve")
    # lá
    d.ellipse([S * 0.56, S * 0.12, S * 0.78, S * 0.28], fill=(74, 148, 82, 255))
    d.ellipse([S * 0.60, S * 0.15, S * 0.74, S * 0.25], fill=(96, 176, 102, 255))
    return with_shadow(Image.alpha_composite(img, layer))


def plum():
    img = sphere((138, 72, 168), spec=0.62, rim=0.38)
    layer = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    d.line([S * 0.5, S * 0.30, S * 0.5, S * 0.72], fill=(104, 52, 132, 190), width=8)
    return with_shadow(Image.alpha_composite(img, layer))


def dragon():
    img = sphere((214, 44, 116), spec=0.6, rim=0.4)
    layer = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    rnd = random.Random(3)
    for row in range(-4, 5):
        for col in range(-4, 5):
            x = S / 2 + col * S * 0.135 + (S * 0.06 if row % 2 else 0)
            y = S / 2 + row * S * 0.15
            if (x - S / 2) ** 2 + (y - S / 2) ** 2 > (S * 0.45) ** 2:
                continue
            d.ellipse([x - S * 0.075, y - S * 0.075, x + S * 0.075, y + S * 0.075],
                      fill=(58, 132, 74, 235))
            d.ellipse([x - S * 0.03, y - S * 0.03, x + S * 0.01, y + S * 0.02],
                      fill=(120, 190, 120, 160))
    return with_shadow(Image.alpha_composite(img, layer))


def bomb():
    img = sphere((44, 46, 54), lx=0.15, ly=0.25, spec=0.9, rim=0.15)
    layer = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    # nắp
    d.rounded_rectangle([S * 0.44, S * 0.20, S * 0.60, S * 0.34], radius=10, fill=(70, 74, 86, 255))
    # dây sáp
    d.line([S * 0.52, S * 0.26, S * 0.66, S * 0.12, S * 0.78, S * 0.20], fill=(206, 186, 150, 255), width=9, joint="curve")
    # lửa
    for i, (rr, aa) in enumerate([(26, 70), (18, 130), (11, 220)]):
        d.ellipse([S * 0.78 - rr, S * 0.10 - rr, S * 0.78 + rr, S * 0.10 + rr],
                  fill=(255, 214 - i * 40, 90 - i * 30, aa))
    d.ellipse([S * 0.74, S * 0.07, S * 0.82, S * 0.15], fill=(255, 250, 220, 255))
    return with_shadow(Image.alpha_composite(img, layer))


def tray_icon():
    img = sphere((226, 92, 62), spec=0.85, rim=0.25, size=160)
    d = ImageDraw.Draw(img)
    d.ellipse([58, 18, 118, 30], fill=(70, 140, 84, 255))
    d.polygon([(80, 22), (128, 4), (104, 30)], fill=(96, 176, 106, 255))
    # lưỡi dao trắng chéo
    layer = Image.new("RGBA", (160, 160), (0, 0, 0, 0))
    dl = ImageDraw.Draw(layer)
    dl.polygon([(20, 140), (52, 140), (140, 20), (118, 6)], fill=(255, 255, 255, 240))
    img = Image.alpha_composite(img, layer)
    img.thumbnail((64, 64), Image.LANCZOS)
    img.save(os.path.join(OUT, "tray.png"))
    print("saved tray.png", img.size)


for fn, name in (
    (watermelon, "watermelon.png"),
    (orange, "orange.png"),
    (lemon, "lemon.png"),
    (apple, "apple.png"),
    (plum, "plum.png"),
    (dragon, "dragon.png"),
    (bomb, "bomb.png"),
):
    save(fn(), name)

tray_icon()