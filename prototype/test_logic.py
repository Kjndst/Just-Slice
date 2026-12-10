# -*- coding: utf-8 -*-
"""Kiểm logic cắt / điểm / combo mà không cần người chơi."""
import os
import sys
import time

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from PySide6.QtWidgets import QApplication  # noqa: E402

import kiem_hoa as K  # noqa: E402

app = QApplication(sys.argv)
sfx = K.Sfx(enabled=False)
ov = K.Overlay(sfx, selftest=True)
ov._park_selftest()
assert len(ov.fruits) == 3, len(ov.fruits)
print("parked:", [(round(f.x), round(f.y), round(f.r), f.asset) for f in ov.fruits])

# cắt đúng từng quả (từ trái sang phải, ngang qua tâm quả)
for f in list(ov.fruits):
    ov._cut(f.x - f.r * 3, f.y, f.x + f.r * 3, f.y, time.perf_counter())

print("score:", ov.score, "remaining:", len(ov.fruits), "combo:", ov.combo)
assert ov.score == 30, ov.score
assert len(ov.fruits) == 0

# đường đi tránh quên không được tính
f = K.Fruit("orange.png", (255, 158, 54), 0, 0, 0, 1, 100, 0, 0, 0, parked=True)
ov.fruits.append(f)
ov._cut(-500, -500, -400, -400, time.perf_counter())
assert ov.score == 30 and len(ov.fruits) == 1
print("miss ok")

# combo phải tăng khi cắt liên tiếp trong thời gian ngắn
ov.combo = 0
ov.combo_t = -10.0
f2 = K.Fruit("lemon.png", (255, 226, 104), 420, 500, 0, 1, 80, 0, 0, 0, parked=True)
f3 = K.Fruit("apple.png", (255, 96, 96), 580, 500, 0, 1, 80, 0, 0, 0, parked=True)
ov.fruits.extend([f2, f3])
now = time.perf_counter()
ov._cut(380, 500, 470, 500, now)
ov._cut(520, 500, 640, 500, now + 0.1)
print("combo after 2 quick cuts:", ov.combo)
assert ov.combo == 2

# vẽ không được lỗi (offscreen)
ov.paused = False
ov.update()
app.processEvents()
print("particles:", len(ov.particles), "texts:", len(ov.texts))
print("LOGIC_OK")