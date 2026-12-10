# Tài nguyên hình và âm  -  Kiếm Hoa 1.0.0-rc1

## Atlas hiện hành

`art/fruit.png` là PNG RGBA 1254 × 1254, gồm 3 × 3 ô 418 px. Thứ tự khớp `Kind`: dưa hấu, quýt, chanh, táo, mận, thanh long, sầu riêng, lựu, bom. Asset được tạo mới bằng ImageGen tích hợp ngày 10/12/2026 theo brief của Kjndst; không lấy từ ảnh tìm kiếm. Mã nguồn và tài nguyên được phân phối theo LICENSE của dự án.

SHA-256 của PNG: `2abfc39f0a3ceced16b36f99809778de70aeaba10854cfc2dc59110fc5baf65a`.

### Prompt tạo hình

Create a brand new square transparent PNG atlas with a perfectly regular 3 by 3 grid of exactly nine whole objects. Every object centered in its own equal square cell, filling approximately 76 percent of its cell, with ample transparent gutters. Strict order left to right: top row whole green striped watermelon, whole mandarin orange with one curved green leaf, whole bright yellow pointed lemon; middle row whole red apple with curved stem and small leaf, whole deep purple plum, whole vivid pink dragon fruit with green curved scales; bottom row whole oval olive-green spiky durian with short woody stem, whole round ruby pomegranate with unmistakable crown calyx and smooth uninterrupted front, round charcoal-blue cartoon bomb with short curling lit fuse and small golden spark.

Art direction: premium playful clean 2D vector-style Illustrator illustration, charming bold asymmetrical silhouettes, confident smooth curved outlines in deep complementary colors, large elegant flat color shapes and just two flat shaded planes, one simple cream highlight shape. Punchy ripe color, tactile succulent feeling through appealing shapes, crisp legible at 96px. Durian spikes clear, broad, graphic and orderly; dragon-fruit scales elegant rounded points. All objects faceless: the game draws facial expressions separately. No gradient shading, airbrushed volume, photorealism, CGI, watercolor, grain, external shadows, text, labels, grid lines, backgrounds, extra objects or cut fruit. Real transparent background.

## Phần do code vẽ

- Khuôn mặt lựu, vỏ sầu riêng hé nứt, mặt cắt, hạt, nước quả, vệt chém và chữ điểm.
- `Art.cs` trace biên pixel alpha ≥ 128, giữ cả khoảng lõm/lỗ. Không dùng đa giác tròn xấp xỉ làm vùng chạm của bom.
- `ScreenDamage.cs` tạo nứt, vệt LCD và mảnh kính theo seed. Hình LCD tổng hợp được dựng một lần, tối đa 1280 px ở cạnh lớn; 24 mảnh dùng chung hình. Không chụp màn hình hoặc nội dung người dùng.
- SFX được tổng hợp bằng PCM trong `Audio.cs`, không dùng sample hoặc nhạc bên thứ ba. Ba biến thể cho tiếng thường, tiếng lựu/sầu riêng; jackpot là chuỗi hạt và âm ngân ngắn. Mixer có giới hạn tám voice.

Hai bitmap nứt/LCD ở bản trước đã được thay bằng renderer này. Icon ứng dụng được giữ từ bản dự án trước. Không cần ImageGen hay công cụ tạo âm để build hoặc chơi game.
