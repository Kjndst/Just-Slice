#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
KIỂM HOA
-------
Overlay cắt hoa quả bằng chuyển động chuột.

- Toàn màn hình, trong suốt, always-on-top, không lấy focus, không bắt chuột.
- Hoa quả xuất hiện từ mép trái/phải bay ngang sang bên kia.
- Di chuột nhanh (hoặc lăn qua) để cắt. Chậm thì không cắt, không làm gián đoạn ứng dụng khác.

Chạy:  python kiem_hoa.py
Thoát: menu tray -> Thoát  (hoặc Ctrl+Alt+Q)
"""

from __future__ import annotations

import json
import math
import os
import queue
import struct
import random
import sys
import tempfile
import threading
import time
import wave

from PySide6.QtCore import Qt, QTimer, QRect
from PySide6.QtGui import (
    QAction,
    QColor,
    QCursor,
    QFont,
    QPainter,
    QPen,
    QPixmap,
)
from PySide6.QtWidgets import QApplication, QMenu, QSystemTrayIcon, QWidget

HERE = os.path.dirname(os.path.abspath(__file__))
ASSETS = os.path.join(HERE, "assets")

FAST_SLICE = 1150.0        # px/s -> nhanh hơn ngưỡng này là đang cắt
TRAIL_LIFE = 0.16          # giây
TRAIL_MIN_SPEED = 260.0    # dưới ngưỡng này đường chém mờ chỉ để đọc vị trí

FRUIT_ASSETS = [
    ("watermelon.png", (255, 74, 74)),
    ("orange.png", (255, 158, 54)),
    ("lemon.png", (255, 226, 104)),
    ("apple.png", (255, 96, 96)),
    ("plum.png", (198, 128, 240)),
    ("dragon.png", (255, 120, 190)),
]


# ----------------------------------------------------------------------------
# Âm thanh sinh bằng code (không cần file tải về)
# ----------------------------------------------------------------------------
class Sfx:
    def __init__(self, enabled=True):
        self.enabled = enabled and sys.platform.startswith("win")
        self.last = 0.0
        self.paths = {}
        if self.enabled:
            try:
                import winsound  # noqa: F401

                self.winsound = winsound
                self.dir = os.path.join(tempfile.gettempdir(), "kiem_hoa_sfx")
                os.makedirs(self.dir, exist_ok=True)
                self._build()
            except Exception:
                self.enabled = False

    def _write(self, name, seconds, fn):
        rate = 22050
        n = int(rate * seconds)
        data = bytearray()
        for i in range(n):
            v = max(-1.0, min(1.0, fn(i / rate)))
            data += struct.pack("<h", int(v * 32000))
        path = os.path.join(self.dir, name + ".wav")
        with wave.open(path, "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(rate)
            w.writeframes(bytes(data))
        self.paths[name] = path

    def _build(self):
        # "cắt": hiss ngắn + tiếng 'tik'
        def slice_fn(t):
            env = math.exp(-t * 55)
            noise = random.uniform(-1, 1) * env * 0.55
            tone = math.sin(2 * math.pi * (760 * math.exp(-t * 22) + 260) * t) * env * 0.55
            return noise + tone

        # "combo": hai nốt cao
        def combo_fn(t):
            env = math.exp(-t * 9)
            f = 1180 if t < 0.07 else 1560
            return math.sin(2 * math.pi * f * t) * env * 0.55

        # "bom": trầm nặng
        def bomb_fn(t):
            env = math.exp(-t * 7)
            f = 150 * math.exp(-t * 6) + 45
            return math.sin(2 * math.pi * f * t) * env * 0.8

        try:
            self._write("slice", 0.11, slice_fn)
            self._write("combo", 0.16, combo_fn)
            self._write("bomb", 0.38, bomb_fn)
        except Exception:
            self.enabled = False

    def play(self, name):
        if not self.enabled:
            return
        now = time.perf_counter()
        if now - self.last < 0.035:
            return
        path = self.paths.get(name)
        if not path:
            return
        self.last = now
        try:
            self.winsound.PlaySound(path, self.winsound.SND_ASYNC | self.winsound.SND_NODEFAULT)
        except Exception:
            pass


# ----------------------------------------------------------------------------
# Toán học
# ----------------------------------------------------------------------------
def _log(*args):
    try:
        if sys.stdout is not None:
            print(*args, flush=True)
    except Exception:
        pass


def seg_hit(x1, y1, x2, y2, cx, cy, r):
    dx, dy = x2 - x1, y2 - y1
    if dx == 0 and dy == 0:
        return math.hypot(cx - x1, cy - y1) <= r
    tt = ((cx - x1) * dx + (cy - y1) * dy) / (dx * dx + dy * dy)
    tt = max(0.0, min(1.0, tt))
    return math.hypot(cx - (x1 + tt * dx), cy - (y1 + tt * dy)) <= r


# ----------------------------------------------------------------------------
# Đồ vật
# ----------------------------------------------------------------------------
class Particle:
    __slots__ = ("x", "y", "vx", "vy", "life", "max_life", "color", "r")

    def __init__(self, x, y, vx, vy, life, color, r):
        self.x, self.y = x, y
        self.vx, self.vy = vx, vy
        self.life = self.max_life = life
        self.color = color
        self.r = r


class Text:
    __slots__ = ("x", "y", "vx", "vy", "life", "max_life", "text", "color", "size")

    def __init__(self, x, y, text, size, color, vy=-55):
        self.x, self.y = x, y
        self.vx = 0
        self.vy = vy
        self.life = self.max_life = 0.9
        self.text = text
        self.color = color
        self.size = size


class Fruit:
    def __init__(self, asset, flesh, x0, y0, vx, travel, r, arc, drift, spin, parked=False):
        self.asset = asset
        self.flesh = flesh
        self.x0 = x0
        self.y0 = y0
        self.vx = vx
        self.travel = travel
        self.t = 0.0
        self.x = x0
        self.y = y0
        self.r = r
        self.arc = arc
        self.drift = drift
        self.spin = spin
        self.angle = random.uniform(0, 360)
        self.parked = parked
        self.dead = False
        self.pix = None


# ----------------------------------------------------------------------------
# Cửa sổ overlay
# ----------------------------------------------------------------------------
class Overlay(QWidget):
    def __init__(self, sfx, selftest=False):
        flags = (
            Qt.FramelessWindowHint
            | Qt.WindowStaysOnTopHint
            | Qt.Tool
            | Qt.WindowTransparentForInput
            | Qt.WindowDoesNotAcceptFocus
        )
        super().__init__(None, flags)
        self.setAttribute(Qt.WA_TranslucentBackground, True)
        self.setAttribute(Qt.WA_ShowWithoutActivating, True)
        self.setAttribute(Qt.WA_TransparentForMouseEvents, True)
        self.setAttribute(Qt.WA_NoSystemBackground, True)
        self.setFocusPolicy(Qt.NoFocus)
        self.setWindowTitle("Kiếm Hoa")

        self.sfx = sfx
        self.selftest = selftest
        self.debug_state = os.environ.get("KIEM_HOA_STATE") == "1"

        self.fruits = []
        self.particles = []
        self.texts = []
        self.trail = []
        self.score = 0
        self.best_combo = 1
        self.combo = 0
        self.combo_t = -10.0
        self.shake = 0.0
        self.flash = 0.0
        self.paused = False
        self.elapsed = 0.0
        self.spawn_timer = 0.6
        self.start = time.perf_counter()
        self.last_t = self.start
        self.last_pos = None
        self._state_t = 0.0

        self.pix = {}
        for name, _ in FRUIT_ASSETS + [("bomb.png", (140, 140, 150))]:
            pm = QPixmap(os.path.join(ASSETS, name))
            if not pm.isNull():
                self.pix[name] = pm

        self.tray = None
        self._score_shown = -1
        self._tooltip_t = 0.0

        self._fit()
        self._install_win32_styles()

        self.timer = QTimer(self)
        self.timer.timeout.connect(self.tick)
        self.timer.start(16)

        self._watch = QTimer(self)
        self._watch.timeout.connect(self._keep_top)
        self._watch.start(3000)

    # -- cửa sổ ---------------------------------------------------------------
    def _fit(self):
        rect = QRect()
        for s in QApplication.screens():
            rect = rect.united(s.geometry())
        self.setGeometry(rect)
        self.w = rect.width()
        self.h = rect.height()
        self.origin = rect.topLeft()

    def _install_win32_styles(self):
        try:
            import ctypes
            from ctypes import wintypes

            user32 = ctypes.WinDLL("user32", use_last_error=True)
            hwnd = int(self.winId())
            GWL_EXSTYLE = -20
            WS_EX_TRANSPARENT = 0x00000020
            WS_EX_NOACTIVATE = 0x08000000
            WS_EX_TOOLWINDOW = 0x00000080
            style = user32.GetWindowLongW(hwnd, GWL_EXSTYLE)
            user32.SetWindowLongW(hwnd, GWL_EXSTYLE,
                                  style | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW)
        except Exception:
            pass

    def _keep_top(self):
        try:
            import ctypes

            user32 = ctypes.WinDLL("user32", use_last_error=True)
            hwnd = int(self.winId())
            HWND_TOPMOST = -1
            user32.SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                                0x0001 | 0x0002)  # SWP_NOMOVE | SWP_NOSIZE
        except Exception:
            pass

    # -- vòng lặp -------------------------------------------------------------
    def tick(self):
        now = time.perf_counter()
        if self.paused:
            self.update()
            return

        dt = min(0.05, max(0.0, now - self.last_t))
        self.last_t = now
        self.elapsed = now - self.start
        try:
            self._tick_body(now, dt)
        except Exception as exc:  # không được làm chết overlay
            if not getattr(self, "_err_shown", False):
                _log("KIEM_HOA_ERR", exc)
                self._err_shown = True

    def _tick_body(self, now, dt):

        gp = QCursor.pos()
        lp = self.mapFromGlobal(gp)

        dist = 0.0
        speed = 0.0
        if self.last_pos is not None:
            dx = lp.x() - self.last_pos.x()
            dy = lp.y() - self.last_pos.y()
            dist = math.hypot(dx, dy)
            speed = dist / dt if dt > 0 else 0.0

        cutting = dist > 2 and speed >= FAST_SLICE
        if self.last_pos is not None and cutting:
            self._cut(self.last_pos.x(), self.last_pos.y(), lp.x(), lp.y(), now)

        if dist > 1.5:
            self.trail.append((lp.x(), lp.y(), now, speed))
        while self.trail and now - self.trail[0][2] > TRAIL_LIFE * 1.6:
            self.trail.pop(0)
        if len(self.trail) > 64:
            del self.trail[:-64]

        self.last_pos = lp

        # hoa quả
        alive = []
        for f in self.fruits:
            if f.parked:
                alive.append(f)
                continue
            f.t += dt
            u = f.t / f.travel
            if u >= 1.0:
                f.dead = True
                continue
            f.x = f.x0 + f.vx * f.t
            f.y = f.y0 - f.arc * math.sin(math.pi * u) + f.drift * u * u
            f.angle += f.spin * dt
            alive.append(f)
        self.fruits = [f for f in alive if not f.dead]

        # hạt & chữ
        for p in self.particles:
            p.x += p.vx * dt
            p.y += p.vy * dt
            p.vy += 420 * dt
            p.life -= dt
        self.particles = [p for p in self.particles if p.life > 0]

        for t in self.texts:
            t.y += t.vy * dt
            t.life -= dt
        self.texts = [t for t in self.texts if t.life > 0]

        self.shake = max(0.0, self.shake - dt * 3.0)
        self.flash = max(0.0, self.flash - dt * 4.0)

        # spawn
        self.spawn_timer -= dt
        if self.spawn_timer <= 0 and len(self.fruits) < 16:
            self._spawn()
            if random.random() < 0.16 and len(self.fruits) < 14:
                self._spawn()
            base = 1.15 - min(0.75, self.elapsed * 0.010)
            self.spawn_timer = base * random.uniform(0.7, 1.3)

        if self.tray is not None and self.score != self._score_shown and now - self._tooltip_t > 0.5:
            self._score_shown = self.score
            self._tooltip_t = now
            try:
                self.tray.setToolTip(f"Kiếm Hoa  -  điểm {self.score}")
            except Exception:
                pass

        if self.selftest or self.debug_state:
            self._state_t += dt
            if self._state_t > 0.2:
                self._state_t = 0.0
                self._write_state()

        self.update()

    def _spawn(self):
        side = -1 if random.random() < 0.5 else 1
        if self.selftest:
            return
        bomb_chance = min(0.16, 0.08 + self.elapsed * 0.0022)
        is_bomb = random.random() < bomb_chance
        if is_bomb:
            asset, flesh = "bomb.png", (140, 140, 150)
        else:
            asset, flesh = random.choice(FRUIT_ASSETS)

        size = random.uniform(0.088, 0.128) * min(self.w, self.h)
        r = size / 2
        travel = random.uniform(3.4, 5.8)
        margin = r + 30
        x0 = -margin if side < 0 else self.w + margin
        # trái -> sang phải, phải -> sang trái
        vx = (self.w + margin * 2) / travel * (-side)
        y0 = random.uniform(0.10, 0.78) * self.h
        f = Fruit(
            asset, flesh, x0, y0, vx, travel, r,
            arc=random.uniform(0.07, 0.14) * self.h,
            drift=random.uniform(0.10, 0.24) * self.h,
            spin=random.uniform(-160, 160),
        )
        f.pix = self.pix.get(asset)
        if f.pix and not f.pix.isNull():
            f.pix = f.pix.scaled(int(size), int(size), Qt.KeepAspectRatio, Qt.SmoothTransformation)
        self.fruits.append(f)

    # -- cắt ------------------------------------------------------------------
    def _cut(self, x1, y1, x2, y2, now):
        hit = [f for f in self.fruits
               if seg_hit(x1, y1, x2, y2, f.x, f.y, f.r * 0.92)]
        if not hit:
            return
        mx, my = (x1 + x2) / 2, (y1 + y2) / 2
        for f in hit:
            if self.selftest and os.environ.get("KIEM_HOA_FREEZE_PARK") == "1" and f.parked:
                continue
            self.fruits.remove(f)
            if f.asset == "bomb.png":
                self.score = max(0, self.score - 50)
                self.flash = 1.0
                self.shake = 0.30
                self._burst(f.x, f.y, [(120, 120, 130), (230, 220, 200), (255, 190, 80)], 26)
                self.texts.append(Text(f.x, f.y - 26, "BOOM!", 26, QColor(255, 120, 90)))
                self.sfx.play("bomb")
            else:
                self.score += 10
                if now - self.combo_t < 0.75:
                    self.combo += 1
                else:
                    self.combo = 1
                self.combo_t = now
                self.best_combo = max(self.best_combo, self.combo)
                self._burst(f.x, f.y, [f.flesh, (255, 255, 255)], 14)
                if self.combo >= 2:
                    self.texts.append(Text(mx, my - 34, f"COMBO x{self.combo}", 26,
                                           QColor(255, 214, 96)))
                    self.sfx.play("combo")
                else:
                    self.texts.append(Text(f.x, f.y - 26, "+10", 16, QColor(255, 244, 220)))
                self.sfx.play("slice")
            if self.selftest:
                print(f"SLICE {f.asset} score={self.score} combo={self.combo}", flush=True)

    def _burst(self, x, y, colors, n):
        for _ in range(n):
            a = random.uniform(0, math.tau)
            sp = random.uniform(90, 430)
            life = random.uniform(0.35, 0.85)
            self.particles.append(Particle(
                x, y, math.cos(a) * sp, math.sin(a) * sp - 120,
                life, random.choice(colors), random.uniform(2, 5.5),
            ))

    # -- vẽ -------------------------------------------------------------------
    def paintEvent(self, _event):
        p = QPainter(self)
        p.setRenderHint(QPainter.Antialiasing, True)
        p.fillRect(self.rect(), QColor(0, 0, 0, 0))
        if self.paused:
            return

        ox = oy = 0.0
        if self.shake > 0:
            s = self.shake * 16
            ox, oy = random.uniform(-s, s), random.uniform(-s, s)
        p.translate(ox, oy)

        now = time.perf_counter()

        if self.flash > 0:
            p.fillRect(self.rect(), QColor(255, 44, 44, int(130 * self.flash)))

        # đường chém
        tr = self.trail
        for i in range(1, len(tr)):
            x1, y1, t1, s1 = tr[i - 1]
            x2, y2, t2, s2 = tr[i]
            age = now - t2
            if age > TRAIL_LIFE:
                continue
            lf = 1.0 - age / TRAIL_LIFE
            sp = min(1.0, s2 / TRAIL_MIN_SPEED)
            if sp <= 0.02:
                continue
            a = (0.20 + 0.80 * min(1.0, s2 / FAST_SLICE)) * lf
            w = (2.0 + 15.0 * min(1.0, s2 / FAST_SLICE)) * lf
            p.setPen(QPen(QColor(255, 214, 140, int(255 * a * 0.30)), w * 3.0,
                          Qt.PenStyle.SolidLine, Qt.PenCapStyle.RoundCap, Qt.PenJoinStyle.RoundJoin))
            p.drawLine(x1, y1, x2, y2)
            p.setPen(QPen(QColor(255, 250, 232, int(255 * a)), w,
                          Qt.PenStyle.SolidLine, Qt.PenCapStyle.RoundCap, Qt.PenJoinStyle.RoundJoin))
            p.drawLine(x1, y1, x2, y2)

        # hoa quả
        for f in self.fruits:
            if f.pix is None or f.pix.isNull():
                continue
            p.save()
            p.translate(f.x, f.y)
            p.rotate(f.angle)
            p.drawPixmap(-f.pix.width() / 2, -f.pix.height() / 2, f.pix)
            p.restore()

        # hạt vương quân
        for pt in self.particles:
            a = max(0.0, pt.life / pt.max_life)
            p.setPen(Qt.NoPen)
            p.setBrush(QColor(pt.color[0], pt.color[1], pt.color[2], int(255 * a)))
            p.drawEllipse(pt.x, pt.y, pt.r, pt.r)

        # chữ
        for t in self.texts:
            a = max(0.0, t.life / t.max_life)
            f = QFont("Segoe UI")
            f.setPixelSize(t.size)
            f.setBold(True)
            p.setFont(f)
            p.setPen(QColor(0, 0, 0, int(150 * a)))
            p.drawText(int(t.x) + 2, int(t.y) + 2, t.text)
            p.setPen(QColor(t.color.red(), t.color.green(), t.color.blue(), int(255 * a)))
            p.drawText(int(t.x), int(t.y), t.text)

        # (không có HUD cố định  -  overlay chỉ còn quả + đường chém)
        # gợi ý mở đầu
        hint_a = 0.0
        if self.elapsed < 9.0:
            hint_a = min(1.0, (self.elapsed - 0.8) / 0.8) * (1 - max(0.0, (self.elapsed - 6.5) / 2.5))
        if hint_a > 0:
            f2 = QFont("Segoe UI")
            f2.setPixelSize(17)
            p.setFont(f2)
            msg = "chuyển động nhanh để cắt"
            p.setPen(QColor(0, 0, 0, int(120 * hint_a)))
            p.drawText(self.rect(), Qt.AlignHCenter | Qt.AlignBottom, msg)
            p.setPen(QColor(255, 255, 255, int(200 * hint_a)))
            p.drawText(self.rect(), Qt.AlignHCenter | Qt.AlignBottom, msg)

        if self.selftest:
            f3 = QFont("Consolas")
            f3.setPixelSize(14)
            p.setFont(f3)
            p.setPen(QColor(120, 255, 180, 220))
            p.drawText(20, 40, f"SCORE {self.score}   FRUITS {len(self.fruits)}   COMBO {self.combo}")

    # -- selftest -------------------------------------------------------------
    def _write_state(self):
        if not (self.selftest or self.debug_state):
            return
        geo = self.geometry()
        data = {
            "score": self.score,
            "w": self.w,
            "h": self.h,
            "geo": [geo.x(), geo.y(), geo.width(), geo.height()],
            "fruits": [[round(f.x, 1), round(f.y, 1), round(f.r, 1), f.asset] for f in self.fruits],
        }
        try:
            with open(os.path.join(HERE, "kiem_hoa_state.json"), "w", encoding="utf-8") as fh:
                json.dump(data, fh)
        except Exception:
            pass

    def _park_selftest(self):
        for f in list(self.fruits):
            if f.parked:
                self.fruits.remove(f)
        for i, fx in enumerate((0.30, 0.50, 0.70)):
            name, flesh = random.choice(FRUIT_ASSETS)
            r = min(self.w, self.h) * 0.075
            f = Fruit(name, flesh, fx * self.w, self.h * 0.52, 0, 1, r, 0, 0, 0, parked=True)
            f.pix = self.pix.get(name)
            if f.pix and not f.pix.isNull():
                f.pix = f.pix.scaled(int(r * 2), int(r * 2), Qt.KeepAspectRatio, Qt.SmoothTransformation)
            self.fruits.append(f)
        if self.selftest:
            print("PARK " + " ".join(f"{f.x:.0f} {f.y:.0f} {f.r:.0f} {f.asset}" for f in self.fruits), flush=True)


# ----------------------------------------------------------------------------
# Tray & hotkey
# ----------------------------------------------------------------------------
def hotkey_loop(q: queue.Queue):
    try:
        import ctypes
        from ctypes import wintypes

        user32 = ctypes.WinDLL("user32", use_last_error=True)
        MOD_ALT, MOD_CONTROL, MOD_NOREPEAT = 0x0001, 0x0002, 0x4000
        mods = MOD_CONTROL | MOD_ALT | MOD_NOREPEAT
        for uid, vk in ((1, ord("Q")), (2, ord("P")), (3, ord("M"))):
            user32.RegisterHotKey(None, uid, mods, vk)
        msg = wintypes.MSG()
        while user32.GetMessageW(ctypes.byref(msg), None, 0, 0) > 0:
            if msg.message == 0x0312:  # WM_HOTKEY
                q.put(int(msg.wParam))
        for uid in (1, 2, 3):
            user32.UnregisterHotKey(None, uid)
    except Exception:
        pass


_MUTEX = None


def single_instance():
    """Chỉ một bản chạy: nếu đã có bản khác thì thoát ngay."""
    global _MUTEX
    try:
        import ctypes

        k32 = ctypes.WinDLL("kernel32", use_last_error=True)
        _MUTEX = k32.CreateMutexW(None, False, "Local\\KiếmHoa_Singleton")
        return k32.GetLastError() != 183
    except Exception:
        return True


def main():
    if not single_instance():
        return
    selftest = "--selftest" in sys.argv
    mute = "--mute" in sys.argv

    app = QApplication(sys.argv)
    app.setQuitOnLastWindowClosed(False)
    app.setApplicationName("Kiếm Hoa")

    sfx = Sfx(enabled=not mute)
    overlay = Overlay(sfx, selftest=selftest)
    overlay.show()
    overlay._park_selftest() if selftest else None

    if not selftest:
        tray = QSystemTrayIcon(QPixmap(os.path.join(ASSETS, "tray.png")), app)
        tray.setToolTip("Kiếm Hoa  -  overlay cắt hoa quả")

        menu = QMenu()
        act_pause = QAction("Tạm dừng", overlay)
        act_pause.setCheckable(True)
        act_pause.toggled.connect(lambda on: setattr(overlay, "paused", on))
        act_sound = QAction("Âm thanh", overlay)
        act_sound.setCheckable(True)
        act_sound.setChecked(sfx.enabled)
        act_sound.toggled.connect(lambda on: setattr(sfx, "enabled", on))
        act_quit = QAction("Thoát", overlay)
        act_quit.triggered.connect(app.quit)
        menu.addAction(act_pause)
        menu.addAction(act_sound)
        menu.addAction(act_quit)
        tray.setContextMenu(menu)
        tray.show()
        _log("TRAY_OK" if tray.isSystemTrayAvailable() else "TRAY_FAIL")

        overlay.tray = tray
        overlay.act_pause = act_pause

        events = queue.Queue()
        threading.Thread(target=hotkey_loop, args=(events,), daemon=True).start()

        def poll_hotkeys():
            while True:
                try:
                    uid = events.get_nowait()
                except queue.Empty:
                    break
                if uid == 1:
                    app.quit()
                elif uid == 2:
                    overlay.paused = not overlay.paused
                    act_pause.blockSignals(True)
                    act_pause.setChecked(overlay.paused)
                    act_pause.blockSignals(False)
                elif uid == 3:
                    sfx.enabled = not sfx.enabled
                    act_sound.blockSignals(True)
                    act_sound.setChecked(sfx.enabled)
                    act_sound.blockSignals(False)

        poll_timer = QTimer()
        poll_timer.timeout.connect(poll_hotkeys)
        poll_timer.start(120)

    app.exec()


if __name__ == "__main__":
    main()