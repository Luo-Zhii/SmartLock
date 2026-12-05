#!/bin/sh
# Cài máy chủ AI SmartLock (Linux/macOS): tạo .venv, cài thư viện, tải mô hình nhận diện.
# Chạy 1 lần:  ./setup.sh      (cần python3 + python3-venv, và Internet cho lần cài đầu)
set -e
cd "$(dirname "$0")"
command -v python3 >/dev/null || { echo "Thiếu python3 (sudo apt install python3 python3-venv python3-pip)"; exit 1; }
[ -d .venv ] || python3 -m venv .venv || { echo "Thiếu venv: sudo apt install python3-venv"; exit 1; }
./.venv/bin/python -m pip install --upgrade pip
./.venv/bin/python -m pip install -r requirements.txt
./.venv/bin/python download_models.py
echo
echo "XONG. Chạy máy chủ AI:  ./run.sh"
echo "Tài khoản admin mặc định: admin / SmartLock@08  -> đổi bằng: ./run.sh set-admin"
