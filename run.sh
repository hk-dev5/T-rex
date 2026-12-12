#!/usr/bin/env bash
set -euo pipefail

SAVE_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/TRexRunner"
mkdir -p "$SAVE_DIR"

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
if [ ! -f "$SAVE_DIR/player.rex" ] && [ -f "$SCRIPT_DIR/player.rex" ]; then
    cp "$SCRIPT_DIR/player.rex" "$SAVE_DIR/player.rex"
fi

if [ -n "${APPDIR:-}" ] && [ -x "$APPDIR/usr/bin/TRexRunner" ]; then
    BIN="$APPDIR/usr/bin/TRexRunner"
elif [ -x "$SCRIPT_DIR/TRexRunner" ]; then
    BIN="$SCRIPT_DIR/TRexRunner"
else
    echo "Lỗi: Không tìm thấy file thực thi TRexRunner" >&2
    exit 1
fi

# Chuyển thư mục làm việc sang $SAVE_DIR để nếu game đọc/ghi tương đối "player.rex"
# thì vẫn ghi vào vùng người dùng có quyền ghi, không ghi vào vùng AppImage chỉ đọc.
cd "$SAVE_DIR"
exec "$BIN"
