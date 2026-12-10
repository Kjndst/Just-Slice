# -*- coding: utf-8 -*-
"""Kiểm cửa sổ thật (final): toạ độ, click-through, topmost, không lấy focus,
và pixel hoa quả trong ảnh chụp màn hình (nếu đang ở chế độ selftest)."""
import ctypes
import sys
import time

from ctypes import wintypes
from PIL import ImageGrab

u = ctypes.WinDLL("user32")
u.GetWindowTextLengthW.restype = ctypes.c_int
u.GetWindowTextW.restype = ctypes.c_int
u.GetWindowTextW.argtypes = [wintypes.HWND, ctypes.c_wchar_p, ctypes.c_int]
u.GetWindowRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]
u.GetWindowLongW.restype = ctypes.c_long
u.GetWindowLongW.argtypes = [wintypes.HWND, ctypes.c_int]
u.GetForegroundWindow.restype = wintypes.HWND
u.SetCursorPos.argtypes = [ctypes.c_int, ctypes.c_int]
u.SetCursorPos.restype = wintypes.BOOL
u.mouse_event.argtypes = [ctypes.c_ulong, ctypes.c_ulong, ctypes.c_ulong, ctypes.c_ulong, ctypes.c_void_p]


def find_windows():
    out = []
    proto = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)

    def cb(h, l):
        n = u.GetWindowTextLengthW(h)
        if n > 0:
            b = ctypes.create_unicode_buffer(n + 1)
            u.GetWindowTextW(h, b, n + 1)
            if "Kiếm Hoa" in b.value:
                out.append(int(h))
        return True

    u.EnumWindows(proto(cb), 0)
    return out


def click(x, y):
    u.SetCursorPos(x, y)
    time.sleep(0.12)
    u.mouse_event(0x0002, 0, 0, 0, 0)
    time.sleep(0.04)
    u.mouse_event(0x0004, 0, 0, 0, 0)


def park_from_log():
    try:
        for line in open("selftest.log", encoding="utf-8", errors="ignore"):
            if line.startswith("PARK"):
                parts = line.split()[1:]
                return [(float(parts[i]), float(parts[i + 1]), float(parts[i + 2]), parts[i + 3])
                        for i in range(0, len(parts), 4)]
    except FileNotFoundError:
        pass
    return []


def main():
    ws = find_windows()
    if not ws:
        print("NO_WINDOW")
        return 1
    hwnd = ws[0]
    r = wintypes.RECT()
    u.GetWindowRect(hwnd, ctypes.byref(r))
    ex = u.GetWindowLongW(hwnd, -20)
    print("hwnd:", hex(hwnd), "rect:", r.left, r.top, r.right, r.bottom)
    print("transparent:", bool(ex & 0x20), "topmost:", bool(ex & 0x8), "noactivate:", bool(ex & 0x08000000))

    before = int(u.GetForegroundWindow())
    click(1200, 700)
    time.sleep(0.5)
    after = int(u.GetForegroundWindow())
    print("focus_stolen:", after == hwnd)

    ok = bool(ex & 0x20) and bool(ex & 0x8) and after != hwnd and (r.right - r.left) >= 2560

    park = park_from_log()
    if park:
        best = 0
        for _ in range(6):
            img = ImageGrab.grab().convert("RGB")
            px = img.load()
            hit = 0
            for x, y, rad, name in park:
                for yy in range(int(y - rad * 0.55), int(y + rad * 0.55)):
                    for xx in range(int(x - rad * 0.55), int(x + rad * 0.55)):
                        rr, gg, bb = px[xx, yy]
                        if max(rr, gg, bb) - min(rr, gg, bb) > 70 and max(rr, gg, bb) > 90:
                            hit += 1
            best = max(best, hit)
            if hit > 300:
                break
            time.sleep(0.4)
        print("park_pixels:", best, "park:", len(park))
        ok = ok and best > 300

    print("FINAL_OK" if ok else "FINAL_FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())