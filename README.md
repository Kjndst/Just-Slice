# Just Slice - Chém Hoa Quả

<p align="center"><img src="docs/icon.png" alt="Just Slice pomegranate mascot" width="240"></p>

Tôi chán lúc làm việc, thế là tiện tay cook ra cái game này.  
I got bored at work, so I ended up cooking this little game.

Nhìn cái tên chắc mọi người cũng biết đây là cái gì rồi.  
You can probably tell what this game is just from the name.

Một game chém hoa quả miễn phí, chạy ngay trên màn hình Windows, với một chút anime, nhạc Fever và quá nhiều sầu riêng.  
A free fruit-slicing game that lives on your Windows desktop, with a little anime energy, Fever beats, and far too many durians.

## Tải game / Download

Tải **Just Slice.exe** từ mục [Releases](https://github.com/Kjndst/Just-Slice/releases) và mở để chơi, không cần cài đặt.  
Download **Just Slice.exe** from [Releases](https://github.com/Kjndst/Just-Slice/releases) and run it without installation.

Yêu cầu Windows 10/11 và đồ họa hỗ trợ Direct3D 11; không cần Python hay Visual C++ Redistributable riêng.  
Requires Windows 10/11 and Direct3D 11-capable graphics; Python and a separate Visual C++ Redistributable are not required.

## Cách chơi / How to play

Đầu tiên, một quả sầu riêng xuất hiện. Phá hết giáp và chém vỡ nó để bắt đầu ván chính.  
First, a durian appears. Break through its armor and slice it apart to start the actual run.

Phá sầu riêng mở màn không được cộng điểm và cũng chưa có điểm hiển thị.  
The opening durian earns no points, and the score stays hidden until the real run begins.

Để nó đập vào màn hình thì thua ngay.  
Let it crash into the screen and it's instant game over.

Di chuyển chuột để vung kiếm chém hoa quả.  
Move the mouse to swing your blade and slice fruit.

**Caps Lock** ẩn game khẩn cấp; nhấn lại để tiếp tục.  
**Caps Lock** instantly hides the game; press it again to resume.

**Esc** cũng ẩn game, nhưng tại Game Over, sau một giây, phím này đưa bạn về sầu riêng mở màn.  
**Esc** also hides the game, but at Game Over, after one second, it returns you to the opening durian.

Bấm biểu tượng trên khay hệ thống để hiện lại game đã ẩn.  
Click the system tray icon to bring back a hidden game.

**Ctrl + Alt + M** tắt/bật tiếng; **Ctrl + Alt + Q** thoát.  
**Ctrl + Alt + M** toggles audio; **Ctrl + Alt + Q** quits.

## Mã nguồn / Source code

Game viết bằng C++17, Win32, Direct3D 11, Direct2D và XAudio2; đồ họa, icon, nhạc và SFX đều nhúng trong EXE.  
The game uses C++17, Win32, Direct3D 11, Direct2D, and XAudio2; graphics, icon, music, and SFX are embedded in the EXE.

Để build trên Windows, cần Visual Studio C++ Build Tools và Windows SDK, rồi chạy:  
To build on Windows, install Visual Studio C++ Build Tools and the Windows SDK, then run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 -Test
```

EXE sau khi build nằm tại `dist/Just Slice.exe`.  
The built executable appears at `dist/Just Slice.exe`.

## Giấy phép / License

**Miễn phí để chơi, mã nguồn mở theo Apache License 2.0.**  
**Free to play and open source under the Apache License 2.0.**

Cứ tải về, sửa, fork, chia sẻ hoặc làm phiên bản của riêng bạn, miễn tuân thủ điều kiện giấy phép và giữ các ghi nhận cần thiết.  
Download, modify, fork, share, or make your own version, as long as you follow the license terms and retain required notices.

Các bản ghi âm bên thứ ba mang giấy phép CC0 1.0 và có thông tin nguồn tại [ASSETS.md](native/ASSETS.md); [NOTICE](NOTICE) ghi các ghi nhận chính.  
Third-party audio recordings are CC0 1.0 and documented in [ASSETS.md](native/ASSETS.md); [NOTICE](NOTICE) includes the main attributions.

## Tác giả / Creator

Được làm bởi **Kjndst** - với chút tình yêu từ **Linh Lan Bang**.  
Made by **Kjndst** - with love from **Linh Lan Bang**.
