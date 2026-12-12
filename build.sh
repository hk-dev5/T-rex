#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

if [ ! -f "main.cpp" ]; then
    echo "Lỗi: Không tìm thấy main.cpp" >&2
    exit 1
fi

g++ main.cpp -o TRexRunner -std=c++17 -O2 -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
echo "Biên dịch thành công: $(pwd)/TRexRunner"
