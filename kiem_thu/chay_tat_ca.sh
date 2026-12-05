#!/bin/sh
# Chạy toàn bộ kiểm thử tự động trên máy tính (Linux/WSL): cần python3, g++, libssl-dev.
set -e
K=$(cd "$(dirname "$0")" && pwd); R=$(dirname "$K"); T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT   # dọn thư mục tạm (thường nằm trong RAM)
echo "== 1. Kiểm tra nối dây Wokwi";        python3 "$R/wokwi/kiem_tra_noi_day.py"
echo; echo "== 2. Logic firmware khóa";       python3 "$K/test_firmware.py"
echo; echo "== 3. Firmware ESP32-CAM"
g++ -std=c++17 -O1 -I "$K/mock_cam" -I "$K/mock" -DCAM_SKETCH="\"$R/SmartLockCam/SmartLockCam.ino\"" -o "$T/cam_test" "$K/cam_test.cpp"
"$T/cam_test"
echo; echo "== 4. Xác thực admin của máy chủ AI (cần ai_server/setup.sh)"
[ -x "$R/ai_server/.venv/bin/python" ] && python3 "$K/test_ai_auth.py" || echo "  (bỏ qua: chưa chạy ai_server/setup.sh)"
echo; echo "(Tùy chọn) Giao diện web thật: npm i playwright; ./build.sh ../SmartLock/smartlock.ino /tmp/lock;"
echo "  python3 bridge.py /tmp/lock 8930 &  rồi  node ui_real.js"
