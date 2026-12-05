"""Kiểm thử logic SmartLock/smartlock.ino chạy trên máy tính (harness.cpp + bộ giả Arduino trong mock/).
Chạy: python3 test_firmware.py   (cần g++ và libssl-dev trên Linux/WSL)
Mỗi hàm test_* ứng với kịch bản TC trong báo cáo. In ĐẠT/SAI từng mục."""
import atexit, hashlib, hmac, json, os, shutil, subprocess, sys, tempfile, traceback

H = os.path.dirname(os.path.abspath(__file__))
O = os.path.dirname(H)
TMP = tempfile.mkdtemp(prefix='smartlock_test_')
atexit.register(shutil.rmtree, TMP, True)   # /tmp thường nằm trong RAM: dọn khi xong
SECRET = 'nhom08-doi-chuoi-bi-mat-nay'
RED, GREEN = 23, 18


def build(name, variant=''):
    exe = os.path.join(TMP, name)
    r = subprocess.run([os.path.join(H, 'build.sh'), O + '/SmartLock/smartlock.ino', exe, variant], capture_output=True, text=True)
    errs = [l for l in (r.stdout + r.stderr).splitlines() if 'error' in l]
    assert not errs, errs
    return exe


def unesc(x):
    out, i = [], 0
    while i < len(x):
        if x[i] == '\\' and i + 1 < len(x):
            out.append('\n' if x[i + 1] == 'n' else x[i + 1]); i += 2
        else:
            out.append(x[i]); i += 1
    return ''.join(out)


class Lock:
    def __init__(self, exe, prefs, fresh=True):
        if fresh and os.path.exists(prefs):
            os.remove(prefs)
        self.p = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, env={**os.environ, 'PREFS_FILE': prefs})
        self.prefs = prefs

    def cmd(self, c):
        self.p.stdin.write(c + '\n'); self.p.stdin.flush()
        out = []
        while True:
            l = self.p.stdout.readline()
            if not l:
                raise RuntimeError('harness chết khi chạy: ' + c)
            l = l.rstrip('\n')
            if l == 'OK':
                return out
            out.append(l)

    def tick(self, ms): self.cmd(f'tick {ms}')

    def req(self, method, path, **kw):
        q = '&'.join(f'{k}={v}' for k, v in kw.items()).replace(' ', '+')
        line = self.cmd(f'req {method} {path} {q}')[0]
        _, code, body = line.split(' ', 2)
        return int(code), unesc(body)

    def post(self, path, **kw):
        code, body = self.req('POST', path, **kw)
        assert code == 200, (code, body)
        return json.loads(body)

    def status(self):
        code, body = self.req('GET', '/status')
        return json.loads(body)          # cũng kiểm JSON hợp lệ

    def out(self):
        l = self.cmd('out')[0].split()[1:]
        return {k: int(v) for k, v in (x.split('=') for x in l)}

    def ser(self, c=None):
        if c is not None:
            self.cmd('serial ' + c)
        return unesc(self.cmd('ser')[0][4:])

    def unlock(self, pin): return self.post('/unlock', pin=pin)

    def face(self, event, name, secret=SECRET, sig=None, score='0.90'):
        code, body = self.req('GET', '/face/nonce')
        nonce = json.loads(body)['nonce']
        s = sig or hmac.new(secret.encode(), f'{nonce}|{event}|{name}'.encode(), hashlib.sha256).hexdigest()
        return nonce, s, self.post('/face', event=event, name=name, score=score, sig=s)

    def close(self):
        self.p.stdin.close(); self.p.wait()


results = []


def check(name, cond, info=''):
    results.append((name, bool(cond), info))
    if not cond:
        raise AssertionError(f'{name}: {info}')


def run(fn):
    try:
        fn()
    except AssertionError:
        pass
    except Exception:
        results.append((fn.__name__, False, traceback.format_exc(limit=2)))


EXE = build('lock_t')
PREF = os.path.join(TMP, 'prefs_t.bin')


def tc01_boot():
    L = Lock(EXE, PREF); L.tick(10)
    o = L.out(); st = L.status()
    check('TC01 khởi động: LED đỏ sáng, relay nghỉ', o['red'] == 1 and o['green'] == 0 and o['relay_lock'] == 1 and o['relay_alarm'] == 1, o)
    check('TC01 web LOCKED + cảnh báo PIN mặc định', st['locked'] and st['weakPin'] and st['fails'] == 0, st)
    gnd = L.cmd('gnd')
    check('GND phụ: 5 chân OUTPUT mức LOW', all('mode=1 level=0' in g for g in gnd) and len(gnd) == 5, gnd)
    s = L.ser()
    check('TC01 Serial in 2 địa chỉ', 'http://192.168.4.1' in s and '/screen' in s, s)
    code, _ = L.req('GET', '/khong-co')
    check('Đường dẫn lạ trả 404', code == 404, code)
    L.close()


def tc02_03_unlock_autolock():
    L = Lock(EXE, PREF); L.tick(10)
    r = L.unlock('1234')
    check('TC02 PIN 1234 mở được', r['ok'] and r['msg'] == 'Mở khóa thành công!', r)
    seq = []
    for _ in range(12):
        L.tick(40); seq.append(L.out()['green'])
    o = L.out()
    check('TC02 relay 1 đóng (mức LOW), LED đỏ tắt', o['relay_lock'] == 0 and o['red'] == 0, o)
    check('TC02 LED xanh nháy 3 lần (80ms) rồi sáng hẳn, không dùng delay', seq[:9] == [0, 1, 1, 0, 0, 1, 1, 0, 0] and all(seq[9:]), seq)
    L.tick(4400)
    check('TC03 chưa đủ 5s vẫn mở', not L.status()['locked'])
    L.tick(200)
    o = L.out(); st = L.status()
    check('TC03 sau 5s tự khóa, LED đỏ sáng', st['locked'] and o['relay_lock'] == 1 and o['red'] == 1, (st, o))
    L.close()


def tc04_06_wrong_lockout():
    L = Lock(EXE, PREF); L.tick(10)
    r = L.unlock('0000')
    check('TC04 sai lần 1: còn 2 lần thử', (not r['ok']) and 'Còn 2' in r['msg'] and L.status()['fails'] == 1, r)
    reds = []
    for _ in range(8):
        L.tick(60); reds.append(L.out()['red'])
    check('TC04 LED đỏ nháy', 0 in reds and 1 in reds, reds)
    L.unlock('1111'); r = L.unlock('2222')
    st = L.status(); o = L.out()
    check('TC05 sai 3 lần: tạm khóa 30s + báo động', 'Tạm khóa 30s' in r['msg'] and st['lockout'] in (30, 31) and st['alarm'], (r, st))
    check('TC05 relay 2 đóng khi báo động', o['relay_alarm'] == 0, o)
    tones = set()
    for _ in range(10):
        L.tick(130); tones.add(L.out()['tone'])
    check('TC05 còi kêu ngắt quãng 2000Hz', tones == {0, 2000}, tones)
    r = L.unlock('1234')
    check('TC06 đang tạm khóa thì PIN đúng cũng bị từ chối', not r['ok'] and 'Thử lại sau' in r['msg'], r)
    r = L.post('/lock')
    check('TC07 "Khóa ngay" không tắt báo động', r['ok'] and L.status()['alarm'])
    L.tick(15000)
    check('Báo động tự tắt sau 15s', not L.status()['alarm'] and L.out()['relay_alarm'] == 1)
    L.tick(15100)
    st = L.status()
    check('Hết 30s thì hết tạm khóa', st['lockout'] == 0, st)
    r = L.unlock('1234')
    check('Hết tạm khóa, PIN đúng mở được và xóa bộ đếm', r['ok'] and L.status()['fails'] == 0, r)
    L.close()


def tc10_validation():
    L = Lock(EXE, PREF); L.tick(10)
    for bad in ('12', 'abcd', '123456789', '12a4', '', '%3Cb%3E'):
        r = L.unlock(bad)
        check(f'TC10 PIN "{bad}" bị từ chối, không tính lần sai', (not r['ok']) and 'không hợp lệ' in r['msg'] and L.status()['fails'] == 0, r)
    r = L.unlock('+1234+')       # có khoảng trắng 2 đầu
    check('trim(): " 1234 " vẫn mở được', r['ok'], r)
    L.close()


def tc11_16_23_changepin_persist():
    L = Lock(EXE, PREF); L.tick(10)
    for weak in ('1111', '1234', '9876', '345678'):
        r = L.post('/changepin', old='1234', new=weak)
        check(f'TC21 PIN yếu {weak} bị từ chối', not r['ok'] and 'dễ đoán' in r['msg'], r)
    r = L.post('/changepin', old='1234', new='12a4')
    check('PIN mới sai định dạng bị từ chối', not r['ok'] and '4-8' in r['msg'], r)
    r = L.post('/changepin', old='1234', new='2580')
    check('TC11 đổi PIN 2580 thành công', r['ok'], r)
    check('TC22 hết cảnh báo PIN mặc định', not L.status()['weakPin'])
    r = L.post('/changepin', old='2580', new='2580')
    check('PIN mới phải khác PIN cũ', not r['ok'] and 'khác' in r['msg'], r)
    L.close()
    raw = open(PREF, 'rb').read()
    check('Flash không chứa PIN dạng chữ', b'2580' not in raw and b'1234' not in raw, raw[:80])
    L = Lock(EXE, PREF, fresh=False); L.tick(10)
    check('TC11 khởi động lại: 1234 bị từ chối', not L.unlock('1234')['ok'])
    check('TC11 khởi động lại: 2580 mở được', L.unlock('2580')['ok'])
    L.close()
    # TC16 + TC17: /changepin dùng chung bộ đếm sai
    L = Lock(EXE, PREF); L.tick(10)
    L.unlock('0000'); L.unlock('0001')
    r = L.post('/changepin', old='9999', new='2580')
    st = L.status()
    check('TC17 sai 2 lần bàn phím + 1 lần PIN cũ = tạm khóa', 'PIN cũ không đúng' in r['msg'] and st['lockout'] > 0 and st['alarm'], (r, st))
    L.close()
    L = Lock(EXE, PREF); L.tick(10)
    for _ in range(3):
        r = L.post('/changepin', old='0000', new='2580')
    check('TC16 sai PIN cũ 3 lần thì tạm khóa', L.status()['lockout'] > 0, r)
    L.close()
    # TC23: board đang chạy bản lần 1 (PIN chữ thường "5678")
    with open(PREF, 'wb') as f:
        f.write(b'pin 4 5678\n')
    L = Lock(EXE, PREF, fresh=False); L.tick(10)
    logs = L.status()['log']
    check('TC23 chuyển PIN cũ sang dạng băm', any('chuyển PIN cũ' in l for l in logs), logs)
    check('TC23 PIN cũ 5678 vẫn mở được', L.unlock('5678')['ok'])
    L.close()
    raw = open(PREF, 'rb').read()
    check('TC23 đã xóa PIN chữ thường khỏi flash', b'pin ' not in raw.split(b'\n')[0] and b'5678' not in raw)


def tc18_20_persist_escalate():
    L = Lock(EXE, PREF); L.tick(10)
    for p in ('0000', '0001', '0002'):
        L.unlock(p)
    check('Tạm khóa lần 1 = 30s', L.status()['lockout'] in (30, 31))
    L.tick(3000); L.close()
    L = Lock(EXE, PREF, fresh=False); L.tick(10)
    st = L.status()
    check('TC18 rút điện khi đang tạm khóa: vẫn tạm khóa lại từ đầu', st['lockout'] >= 29 and any('tạm khóa lại' in l for l in st['log']), st)
    L.tick(31000)
    for p in ('0000', '0001', '0002'):
        r = L.unlock(p)
    st = L.status()
    check('TC20 lần tạm khóa thứ 2 = 60s', 'Tạm khóa 60s' in r['msg'] and st['lockout'] in (60, 61), (r, st))
    L.tick(61000)
    for p in ('0000', '0001', '0002'):
        r = L.unlock(p)
    check('Lần thứ 3 = 120s', 'Tạm khóa 120s' in r['msg'], r)
    L.tick(121000)
    for i in range(3):
        for p in ('0000', '0001', '0002'):
            r = L.unlock(p)
        secs = int(r['msg'].split('Tạm khóa ')[1].rstrip('s'))
        L.tick(secs * 1000 + 1000)
    check('Tạm khóa dừng ở tối đa 480s', secs == 480, r)
    r = L.unlock('1234')
    check('PIN đúng xóa cấp tạm khóa', r['ok'])
    for p in ('0000', '0001', '0002'):
        r = L.unlock(p)
    check('Sau khi mở đúng, lần tạm khóa kế tiếp về 30s', 'Tạm khóa 30s' in r['msg'], r)
    L.close()
    # TC19: sai 2 lần, rút điện, sai thêm 1
    L = Lock(EXE, PREF); L.tick(10); L.unlock('0000'); L.unlock('0001'); L.close()
    L = Lock(EXE, PREF, fresh=False); L.tick(10)
    check('TC19 bộ đếm sai giữ qua mất điện', L.status()['fails'] == 2)
    L.unlock('0002')
    check('TC19 sai thêm 1 lần là tạm khóa', L.status()['lockout'] > 0)
    L.close()


def tc12_24_buttons():
    L = Lock(EXE, PREF); L.tick(10)
    for p in ('0000', '0001', '0002'):
        L.unlock(p)
    L.cmd('gpio 32 0'); L.tick(60); L.cmd('gpio 32 1'); L.tick(60)
    st = L.status()
    check('TC12/TC15 nút EXIT mở cửa và tắt báo động', (not st['locked']) and not st['alarm'], st)
    L.tick(6000)
    for p in ('0003', '0004', '0005'):
        L.unlock(p)
    L.cmd('gpio 13 0'); L.tick(60); L.cmd('gpio 13 1'); L.tick(60)
    st = L.status()
    check('TC12 nút LOCK khóa và tắt báo động', st['locked'] and not st['alarm'], st)
    L.close()
    L = Lock(EXE, PREF); L.tick(10)
    L.unlock('0000'); L.tick(20)          # LED đỏ đang nháy (720ms)
    L.cmd('gpio 32 0'); L.tick(60)
    check('TC24 bấm EXIT ngay lúc LED đang nháy: phản hồi trong 60ms', not L.status()['locked'])
    L.cmd('gpio 32 1'); L.tick(60)
    L.close()
    # chống dội: nhấp nháy < 50ms không tính
    L = Lock(EXE, PREF); L.tick(100)
    L.cmd('gpio 32 0'); L.tick(5); L.cmd('gpio 32 1'); L.tick(5); L.cmd('gpio 32 0'); L.tick(5); L.cmd('gpio 32 1'); L.tick(100)
    check('Chống dội: xung nhiễu 5ms không mở cửa', L.status()['locked'])
    L.cmd('gpio 32 0'); L.tick(49)
    check('Chống dội: giữ 49ms chưa tính', L.status()['locked'])
    L.tick(2)
    check('Chống dội: giữ đủ 50ms thì mở', not L.status()['locked'])
    L.cmd('gpio 32 1'); L.tick(100)
    L.close()


def ping_scan(L):
    code, body = L.req('GET', '/face/ping')
    return json.loads(body).get('scan', 0)


def tc13_14_pir():
    """PIR chỉ đánh thức camera (yêu cầu quét mặt). KHÔNG bao giờ tự báo động. Không còn LED vàng."""
    L = Lock(EXE, PREF)
    ping_scan(L)                                   # máy AI trực tuyến
    for _ in range(3):
        L.cmd('gpio 35 1'); L.tick(1000); L.cmd('gpio 35 0'); L.tick(1000)
    check('PIR: 30 giây đầu bị bỏ qua, không yêu cầu quét', ping_scan(L) == 0 and not L.status()['alarm'])
    L.tick(30000); ping_scan(L)
    L.cmd('gpio 35 1'); L.tick(500)
    st = L.status(); o = L.out()
    check('TC40 PIR thấy người: chỉ yêu cầu quét mặt, chưa báo động', ping_scan(L) > 0 and st['motion'] and not st['alarm'], (st, o))
    check('TC13 không còn LED vàng (không có chân/giá trị yellow)', 'yellow' not in o and set(o) >= {'red', 'green'}, o)
    L.cmd('gpio 35 0'); L.tick(500)
    for _ in range(6):                             # PIR nhiễu / vẫy liên tục nhiều lần
        L.tick(9000); ping_scan(L)
        L.cmd('gpio 35 1'); L.tick(500); L.cmd('gpio 35 0'); L.tick(500)
    check('TC14 PIR kích nhiều lần: KHÔNG báo động', not L.status()['alarm'])
    L.close()
    L = Lock(EXE, PREF); L.tick(31000); ping_scan(L)
    L.cmd('gpio 35 1'); L.tick(300); L.cmd('gpio 35 0'); L.tick(300)
    first = ping_scan(L)
    L.cmd('gpio 35 1'); L.tick(300); L.cmd('gpio 35 0'); L.tick(300)
    check('Chống nhiễu: 2 xung PIR trong 8s chỉ tạo 1 lần quét', first > 0 and ping_scan(L) == first, (first,))
    L.unlock('1234'); L.tick(10)
    check('Cửa đang mở: PIR không yêu cầu quét, không báo động', not L.status()['alarm'])
    L.close()


def tc38_scan_alarm_rules():
    """Báo động CHỈ khi sai PIN hoặc sai mặt. Không có mặt / mặt đúng / PIR không báo động."""
    L = Lock(EXE, PREF); L.tick(10); ping_scan(L)
    r = L.post('/face/scan')
    check('TC38 nút Quét mặt trên web: yêu cầu thành công', r['ok'] and ping_scan(L) > 0, r)
    _, _, r = L.face('noface', 'none', score='0')
    st = L.status()
    check('TC38 không thấy mặt: KHÔNG báo động, cửa vẫn khóa', not st['alarm'] and st['locked'], (r, st))
    L.tick(9000)
    _, _, r = L.face('match', 'Duy')
    check('TC38 mặt đúng: mở cửa, không báo động', not L.status()['locked'] and not L.status()['alarm'], r)
    L.tick(6000)
    _, _, r = L.face('unknown', 'unknown', score='0.12')
    st = L.status()
    check('TC38 MẶT SAI 1 lần: báo động ngay (còi + relay 2)', st['alarm'] and L.out()['relay_alarm'] == 0, st)
    L.close()
    L = Lock(EXE, PREF); L.tick(10)
    for p in ('0000', '0001'):
        L.unlock(p)
    check('TC38 PIN sai 2 lần: chưa báo động', not L.status()['alarm'])
    L.unlock('0002')
    check('TC38 PIN sai 3 lần: báo động', L.status()['alarm'])
    L.close()


def tc25_33_face():
    L = Lock(EXE, PREF); L.tick(10)
    check('Chưa có máy chủ AI: báo mất kết nối', not L.status()['ai']['online'])
    L.req('GET', '/face/ping')
    check('TC26 có ping: Camera AI trực tuyến', L.status()['ai']['online'])
    L.tick(15100)
    check('TC26 quá 15s không ping: mất kết nối', not L.status()['ai']['online'])
    for p in ('0000', '0001', '0002'):
        L.unlock(p)
    nonce, sig, r = L.face('match', 'Duy')
    st = L.status()
    check('TC27/TC30 khuôn mặt đúng: mở cửa, xóa tạm khóa', r['ok'] and not st['locked'] and st['lockout'] == 0 and st['fails'] == 0 and st['ai']['last'] == 'Duy', (r, st))
    r = L.post('/face', event='match', name='Duy', score='0.9', sig=sig)
    check('TC32 gửi lại gói cũ: Nonce hết hạn', not r['ok'] and 'Nonce' in r['msg'], r)
    L.tick(6000)
    _, _, r = L.face('match', 'Duy', secret='sai-bi-mat')
    check('TC31 chữ ký sai bị từ chối, cửa không mở', not r['ok'] and 'Chữ ký sai' in r['msg'] and L.status()['locked'], r)
    code, body = L.req('GET', '/face/nonce'); n = json.loads(body)['nonce']
    sig = hmac.new(SECRET.encode(), f'{n}|match|Duy'.encode(), hashlib.sha256).hexdigest()
    r = L.post('/face', event='match', name='Uy', score='0.9', sig=sig)
    check('Đổi tên trong gói tin: chữ ký sai', not r['ok'] and 'Chữ ký sai' in r['msg'], r)
    _, _, r = L.face('match', '<b>x</b>')
    check('Tên chứa HTML: dữ liệu không hợp lệ', not r['ok'] and 'không hợp lệ' in r['msg'], r)
    code, body = L.req('GET', '/face/nonce'); L.tick(10500)
    n = json.loads(body)['nonce']
    sig = hmac.new(SECRET.encode(), f'{n}|match|Duy'.encode(), hashlib.sha256).hexdigest()
    r = L.post('/face', event='match', name='Duy', score='0.9', sig=sig)
    check('Nonce quá 10 giây: bị từ chối', not r['ok'] and 'Nonce' in r['msg'], r)
    check('Sau các lần giả mạo cửa vẫn khóa', L.status()['locked'])
    _, _, r = L.face('noface', 'none', score='0')
    check('Không thấy mặt: không báo động', not L.status()['alarm'])
    _, _, r = L.face('unknown', 'unknown', score='0.12')
    st = L.status()
    check('TC28 mặt sai: báo động ngay', st['alarm'] and st['ai']['last'] == 'Người lạ', st)
    st_json = json.dumps(st, ensure_ascii=False)
    check('/status không lộ PIN, hash, salt', '1234' not in st_json and 'hash' not in st_json and 'salt' not in st_json)
    L.close()


def tc29_2fa():
    exe = build('lock_2fa', 'const bool FACE_2FA       = false;=>const bool FACE_2FA       = true;')
    L = Lock(exe, PREF); L.tick(10)
    r = L.unlock('1234')
    check('TC29 2 lớp: chỉ PIN thì không mở', not r['ok'] and 'camera' in r['msg'] and L.status()['locked'], r)
    _, _, r = L.face('match', 'Duy')
    st = L.status()
    check('TC29 nhận diện xong: chờ PIN, chưa mở', r['ok'] and st['locked'] and st['ai']['need2fa'] > 0, (r, st))
    r = L.unlock('1234')
    check('TC29 mặt + PIN trong 30s: mở', r['ok'] and not L.status()['locked'], r)
    L.tick(6000)
    _, _, r = L.face('match', 'Duy'); L.tick(31000)
    r = L.unlock('1234')
    check('TC29 quá 30s sau nhận diện: PIN không mở được', not r['ok'], r)
    L.close()


def tc35_37_serial_wokwi():
    exe = build('lock_wokwi', '// #define WOKWI_SIM=>#define WOKWI_SIM')
    L = Lock(exe, PREF); L.tick(10)
    check('Bản Wokwi vào mạng Wokwi-GUEST', 'STA:Wokwi-GUEST' in L.cmd('wifi')[0])
    L.ser()
    s = L.ser('pin 1234')
    check('TC35 Serial "pin 1234" mở cửa', 'Mở khóa thành công' in s and not L.status()['locked'], s)
    L.tick(5100)
    for p in ('0000', '0001', '0002'):
        s = L.ser('pin ' + p)
    check('TC36 Serial sai 3 lần: tạm khóa + báo động', 'Tạm khóa 30s' in s and L.status()['alarm'], s)
    s = L.ser('status')
    check('Serial "status" in trạng thái', 'Cửa: KHÓA' in s and 'báo động: BẬT' in s, s)
    s = L.ser('face Duy')
    check('TC37 Serial "face Duy" mở cửa', 'Đã mở khóa cho Duy' in s and not L.status()['locked'], s)
    L.tick(5100)
    L.cmd('serial lock')
    s = L.ser('face none')
    check('TC37 "face none" (không thấy mặt): không báo động', not L.status()['alarm'], s)
    s = L.ser('face ?')
    check('TC37 "face ?" (mặt sai): báo động', L.status()['alarm'], s)
    L.cmd('serial lock'); L.tick(100)
    s = L.ser('scan')
    check('Serial "scan": giả lập yêu cầu quét mặt của AI Cam', 'AI Cam' in s, s)
    L.cmd('gpio 17 0'); L.tick(400); L.cmd('gpio 17 1'); L.tick(300)
    check('Wokwi nút AI mặt quen (GPIO17): mở cửa', not L.status()['locked'], L.status())
    L.tick(5100); L.cmd('gpio 16 0'); L.tick(400); L.cmd('gpio 16 1'); L.tick(300)
    check('Wokwi nút AI mặt lạ (GPIO16): báo động', L.status()['alarm'], L.status())
    s = L.ser('doipin 1234 2580')
    check('Serial "doipin" đổi PIN', 'Đổi PIN thành công' in s, s)
    s = L.ser('xyz')
    check('Serial lệnh lạ: in danh sách lệnh', 'Lệnh:' in s and 'face' in s, s)
    L.close()
    L = Lock(EXE, PREF); L.tick(10)
    s = L.ser('face Duy')
    check('Bản mạch thật KHÔNG có lệnh "face"', 'Lệnh:' in s and L.status()['locked'] and 'face' not in s.split('Lệnh:')[1], s)
    L.close()


for fn in (tc01_boot, tc02_03_unlock_autolock, tc04_06_wrong_lockout, tc10_validation, tc11_16_23_changepin_persist,
           tc18_20_persist_escalate, tc12_24_buttons, tc13_14_pir, tc38_scan_alarm_rules, tc25_33_face, tc29_2fa, tc35_37_serial_wokwi):
    run(fn)

ok = sum(1 for _, g, _ in results if g)
for n, g, info in results:
    print(('ĐẠT ' if g else 'SAI ') + n + ('' if g else f'  <-- {str(info)[:300]}'))
print(f'\nTổng: {ok}/{len(results)} đạt')
sys.exit(0 if ok == len(results) else 1)
