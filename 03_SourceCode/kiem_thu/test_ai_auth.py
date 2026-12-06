"""Kiểm thử xác thực admin của máy chủ AI (ai_server/face_ai.py serve).
Chạy: python3 test_ai_auth.py   (cần đã chạy ai_server/setup.sh để có .venv + mô hình)
Tự chạy máy chủ ở cổng 8099 rồi tắt; không cần camera/khóa thật."""
import os, subprocess, sys, time
import requests

H = os.path.dirname(os.path.abspath(__file__))
AI = os.path.join(os.path.dirname(H), 'ai_server')
PY = os.path.join(AI, '.venv', 'bin', 'python')
if not os.path.exists(PY):
    PY = sys.executable
B = 'http://127.0.0.1:8099'
srv = subprocess.Popen([PY, 'face_ai.py', 'serve', '--port', '8099'], cwd=AI, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
res = []


def check(n, c):
    res.append(bool(c)); print(('ĐẠT ' if c else 'SAI ') + n)


try:
    for _ in range(60):
        try:
            requests.get(B + '/login', timeout=1); break
        except Exception:
            time.sleep(0.5)
    s = requests.Session()
    check('TC39 chưa đăng nhập: /api/people bị 401', s.get(B + '/api/people').status_code == 401)
    r = s.get(B + '/enroll', allow_redirects=False)
    check('TC39 chưa đăng nhập: /enroll chuyển về /login', r.status_code == 302 and r.headers['Location'] == '/login')
    check('TC39 chưa đăng nhập: không tải ảnh lên được (401)', s.post(B + '/api/enroll/upload', data={'name': 'x'}).status_code == 401)
    check('TC39 chưa đăng nhập: không xóa người được (401)', s.delete(B + '/api/people/x').status_code == 401)
    check('TC39 trang /login mở được', s.get(B + '/login').status_code == 200)
    check('TC39 sai mật khẩu: 401', s.post(B + '/api/login', json={'user': 'admin', 'pass': 'sai'}).status_code == 401)
    check('TC39 đúng tài khoản: 200', s.post(B + '/api/login', json={'user': 'admin', 'pass': 'SmartLock@08'}).status_code == 200)
    check('TC39 đã đăng nhập: xem được danh sách và trang /enroll', s.get(B + '/api/people').status_code == 200 and s.get(B + '/enroll').status_code == 200)
    s.post(B + '/api/logout')
    check('TC39 đăng xuất xong: lại bị 401', s.get(B + '/api/people').status_code == 401)
    for _ in range(6):
        c = requests.post(B + '/api/login', json={'user': 'admin', 'pass': 'x'}).status_code
    check('TC39 sai 5 lần: khóa đăng nhập (429), kể cả mật khẩu đúng',
          c == 429 and requests.post(B + '/api/login', json={'user': 'admin', 'pass': 'SmartLock@08'}).status_code == 429)
finally:
    srv.terminate()
print(f'\nTổng: {sum(res)}/{len(res)} đạt')
sys.exit(0 if all(res) else 1)
