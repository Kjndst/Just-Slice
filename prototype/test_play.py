# -*- coding: utf-8 -*-
"""Chơi thử thật: kéo chuột nhanh qua một quả và xem điểm tăng."""
import json
import os
import sys
import time

import ctypes
from ctypes import wintypes

STATE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "kiem_hoa_state.json")
u = ctypes.WinDLL("user32")
u.SetCursorPos.argtypes = [ctypes.c_int, ctypes.c_int]
u.SetCursorPos.restype = wintypes.BOOL


def read():
    for _ in range(60):
        try:
            with open(STATE, encoding="utf-8") as fh:
                return json.load(fh)
        except Exception:
            time.sleep(0.1)
    return None


def move(x, y):
    u.SetCursorPos(int(x), int(y))


data = read()
if not data:
    print("NO_STATE")
    sys.exit(2)
print("start score:", data["score"], "fruits:", len(data["fruits"]))

cands = [f for f in data["fruits"] if f[3] != "bomb.png" and f[2] > 80]
if not cands:
    print("NO_TARGET")
    sys.exit(2)
x, y, r, name = cands[0]
print("target:", name, int(x), int(y), "r", int(r))

move(x - r * 2, y)
time.sleep(0.05)
move(x + r * 2, y)
time.sleep(0.6)

data2 = read()
print("end score:", data2["score"], "fruits:", len(data2["fruits"]))
delta = data2["score"] - data["score"]
print("DELTA:", delta)
sys.exit(0 if delta >= 10 else 1)