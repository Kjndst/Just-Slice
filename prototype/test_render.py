# -*- coding: utf-8 -*-
"""Kiểm lớp vẽ: quả phải nằm đúng vị trí, nền phải trong suốt."""
import os
import sys

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from PySide6.QtCore import Qt  # noqa: E402
from PySide6.QtGui import QPixmap  # noqa: E402
from PySide6.QtWidgets import QApplication  # noqa: E402

import kiem_hoa as K  # noqa: E402

app = QApplication(sys.argv)
ov = K.Overlay(K.Sfx(enabled=False), selftest=True)
ov._park_selftest()
ov.resize(ov.w, ov.h)

img = QPixmap(ov.w, ov.h)
img.fill(Qt.transparent)
ov.render(img)
img = img.toImage()

ok = True
for f in ov.fruits:
    x, y = int(f.x), int(f.y)
    r = max(6, int(f.r * 0.45))
    opaque = total = 0
    sat_sum = 0
    for yy in range(y - r, y + r + 1):
        for xx in range(x - r, x + r + 1):
            c = img.pixelColor(xx, yy)
            total += 1
            if c.alpha() > 200:
                opaque += 1
                sat_sum += c.saturation()
    mean_sat = sat_sum / max(1, opaque)
    good = opaque / total > 0.75 and mean_sat > 60
    print(f"fruit {f.asset:16s} ({x},{y}) opaque={opaque/total:.2f} mean_sat={mean_sat:.0f} ok={good}")
    ok &= good

# điểm trống giữa hai quả và góc màn hình phải trong suốt
gap = img.pixelColor(int((ov.fruits[0].x + ov.fruits[1].x) / 2), int(ov.fruits[0].y))
corner = img.pixelColor(4, 4)
print("gap:", gap.getRgb(), "corner:", corner.getRgb())
ok &= gap.alpha() < 40 and corner.alpha() < 40

# khung hình có kích thước đúng
print("size:", ov.w, ov.h, "paint ok:", ok)
print("RENDER_OK" if ok else "RENDER_FAIL")
sys.exit(0 if ok else 1)