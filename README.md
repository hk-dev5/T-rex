# T-Rex Runner

Game T-Rex Runner viết bằng C++17 và raylib.

## Cài đặt và chạy trên Linux (x86-64)

1. Lấy file `dist/linux/TRexRunner.AppImage`.
2. Mở terminal tại thư mục chứa file, cấp quyền thực thi và chạy:

```bash
chmod +x TRexRunner.AppImage
./TRexRunner.AppImage
```

- Nếu mạy thiếu FUSE khi mở AppImage, giải nén rồi chạy trực tiếp:

```bash
./TRexRunner.AppImage --appimage-extract
./squashfs-root/AppRun
```
- Dữ liệu lưu (`player.rex`) nằm ở `~/.local/share/TRexRunner/player.rex` để không bị mất khi cập nhật game.

## Cài đặt và chạy trên Windows (x86-64)

1. Copy file `dist/windows/TRexRunner.exe` vào một thư mục có quyền ghi (ví dụ `Desktop\TRExRunner\`).
2. Nhấp dúp vào `TRExRunner.exe` 