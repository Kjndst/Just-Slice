# 🍉 Kiếm Hoa

Overlay cắt hoa quả bằng chuyển động chuột. Chạy chay phía trên mọi ứng dụng,
chỉ hiện hoa quả và đường chém  -  nền trong suốt, không lấy focus, không chặn chuột.

## Cách chơi

- **Di chuột nhanh** qua hoa quả để cắt. Chậm thì không cắt (giúp bạn làm việc
  bình thường không bị cắt ngang).
- Cắt nhiều quả trong một nhịp → **COMBO**, điểm cao hơn.
- **Bom** không cho điểm, trừ 50 điểm và nháy đỏ. Cứ trượt qua là được.
- Điểm ở tooltip icon khay hệ thống. Không có HUD chen giữa màn hình.

## Chạy

Double-click `run.bat`. Hoặc từ terminal:

```
python kiem_hoa.py
```

Lần đầu cần `pip install PySide6` (run.bat tự kiểm tra và cài nếu thiếu).

Thoát: chuột phải icon khay hệ thống → **Thoát**, hoặc `Ctrl+Alt+Q`.
Tạm dừng: menu khay → **Tạm dừng** (hoặc `Ctrl+Alt+P`). Tắt tiếng: `Ctrl+Alt+M`.

## Vì sao nó không gián đoạn bạn chơi game / xem YouTube / làm việc

- Cửa sổ toàn màn hình, trong suốt, always-on-top, dạng tool window (không lên taskbar).
- Bật `WS_EX_TRANSPARENT` + `WS_EX_NOACTIVATE`: chuột và phím **đi qua** nó bình thường.
- Không cần nhấn chuột: cắt bằng chuyển động nhanh, nên không có cú click nào bị nuốt.
- Đọc vị trí chuột bằng `QCursor.pos()` (toàn cục), không bắt event cửa sổ.

## Tự khởi động khi đăng nhập

Mình đã thêm shortcut vào `shell:startup` (`Win+R` → `shell:startup` để xem).
Muốn bỏ: xoá file shortcut đó. Muốn tạm bỏ hiện tại: menu khay → Tạm dừng.

## Các file

| File | Tác dụng |
| --- | --- |
| `kiem_hoa.py` | Engine overlay (chạy chính) |
| `run.bat` | Launcher (dùng pythonw, không cửa sổ console) |
| `assets/*.png` | Hoa quả, bom, icon khay (đã tạo sẵn) |
| `make_assets.py` | Tạo lại asset (cần Pillow) |
| `test_logic.py`, `test_render.py` | Kiểm thử logic/lớp vẽ (không cần màn hình) |

Muốn chỉnh độ khó/ngưỡng cắt: mở `kiem_hoa.py`, sửa các hằng số đầu file
(`FAST_SLICE`, tỉ lệ bom, tốc độ spawn) rồi chạy lại.

## Kiểm tra

```
python test_logic.py     # cắt/tránh bom/combo/điểm
python test_render.py    # quả vẽ đúng vị trí, nền trong suốt
```