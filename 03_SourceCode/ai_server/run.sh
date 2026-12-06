#!/bin/sh
# Chạy máy chủ AI SmartLock (mặc định: serve = trang nạp mặt + quét mặt theo yêu cầu).
#   ./run.sh                 chạy server
#   ./run.sh set-admin       đặt tài khoản / mật khẩu admin
#   ./run.sh enroll          học ảnh trong faces/<Tên>/*.jpg
#   ./run.sh check anh.jpg   thử nhận diện 1 ảnh
cd "$(dirname "$0")"
[ -x .venv/bin/python ] || { echo "Chưa cài. Chạy ./setup.sh trước."; exit 1; }
[ $# -eq 0 ] && set -- serve
exec ./.venv/bin/python face_ai.py "$@"
