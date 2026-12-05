#!/usr/bin/env python3
"""
Máy chủ AI nhận diện khuôn mặt cho SmartLock (Nhóm 08).

Luồng: ESP32-CAM (/capture) --ảnh JPEG--> máy này --YuNet + SFace--> khóa ESP32 (/face, ký HMAC)

Lệnh:
  python face_ai.py serve                  CHẠY CHÍNH: trang nạp mặt (cổng 8080) + chờ khóa yêu cầu quét
                                           (PIR có người -> khóa gọi -> chụp 2-3 ảnh -> nhận diện -> báo về khóa)
  python face_ai.py enroll                 Học khuôn mặt từ ảnh trong faces/<Tên>/*.jpg
  python face_ai.py enroll-cam --name Duy  Chụp 15 ảnh từ ESP32-CAM để học khuôn mặt "Duy"
  python face_ai.py check anh.jpg          Nhận diện 1 ảnh, lưu ảnh có khung vào anh_ketqua.jpg
  python face_ai.py run [--show]           Chạy liên tục: lấy ảnh camera, nhận diện, báo về khóa

Mô hình (thư mục models/, của OpenCV Zoo, giấy phép Apache-2.0 / MIT):
  face_detection_yunet_2023mar.onnx   phát hiện khuôn mặt + 5 điểm mốc (mắt, mũi, miệng)
  face_recognition_sface_2021dec.onnx trích đặc trưng 128 chiều để so khớp khuôn mặt
"""
import argparse
import glob
import hashlib
import hmac
import json
import os
import re
import sys
import time

os.environ.setdefault("OPENCV_LOG_LEVEL", "ERROR")   # ẩn cảnh báo nội bộ của OpenCV
import cv2
import numpy as np
import requests

HERE = os.path.dirname(os.path.abspath(__file__))
DET_MODEL = os.path.join(HERE, "models", "face_detection_yunet_2023mar.onnx")
REC_MODEL = os.path.join(HERE, "models", "face_recognition_sface_2021dec.onnx")
DB_PATH = os.path.join(HERE, "faces_db.json")
CONFIG_PATH = os.path.join(HERE, "config.json")
NAME_RE = re.compile(r"^[A-Za-z0-9 _.\-]{1,24}$")   # khớp isValidName() trong smartlock.ino

DEFAULT_CONFIG = {
    "cam_url": "http://192.168.4.50",
    "cam_key": "nhom08-cam-key",
    "lock_url": "http://192.168.4.1",
    "lock_secret": "nhom08-doi-chuoi-bi-mat-nay",
    "threshold": 0.363,       # ngưỡng cosine của SFace (OpenCV khuyến nghị 0.363)
    "det_score": 0.85,        # độ tin cậy tối thiểu khi phát hiện mặt
    "min_face_px": 60,        # mặt nhỏ hơn (đứng quá xa) thì bỏ qua
    "confirm_frames": 3,      # cùng 1 người trong 3 ảnh liên tiếp mới báo mở khóa
    "unknown_frames": 5,      # người lạ trong 5 ảnh liên tiếp mới báo người lạ
    "cooldown_s": 8,          # sau khi báo, chờ 8 giây mới báo lại cùng kết quả
    "interval_s": 0.3,        # khoảng cách giữa 2 lần lấy ảnh
    "ping_s": 5,              # báo "còn sống" cho khóa mỗi 5 giây
    "web_port": 8080,         # cổng trang nạp mặt (serve)
    "poll_s": 0.5,            # serve: hỏi khóa "có yêu cầu quét không" mỗi 0,5 giây (chưa xử lý ảnh)
    "scan_max_frames": 6,     # serve: tối đa 6 ảnh cho một lần quét (khoảng 2 giây)
    "scan_gap_s": 0.25,       # serve: khoảng cách giữa 2 ảnh trong một lần quét
    "scan_votes": 2,          # serve: cùng một người trong 2 ảnh mới mở cửa
    "admin_user": "admin",    # tài khoản quản trị: BẮT BUỘC đăng nhập mới được thêm/xóa khuôn mặt
    "admin_pass": "SmartLock@08",  # mật khẩu mặc định, ĐỔI bằng: python face_ai.py set-admin (sẽ lưu băm PBKDF2)
    "admin_session_s": 300,   # phiên đăng nhập hết hạn sau 5 phút -> thêm mặt lại phải nhập mật khẩu
    "login_max_fails": 5,     # sai mật khẩu 5 lần -> khóa đăng nhập tạm thời
    "login_lock_s": 60,       # thời gian khóa đăng nhập (giây)
    "max_upload_px": 1280,    # serve: ảnh tải lên lớn hơn thì thu nhỏ trước khi nhận diện
}


def hash_pw(pw, salt=None):
    salt = salt or os.urandom(16).hex()
    h = hashlib.pbkdf2_hmac("sha256", pw.encode(), bytes.fromhex(salt), 100000).hex()
    return f"{salt}${h}"


def check_pw(cfg, user, pw):
    """So khớp tài khoản admin (thời gian không đổi). Ưu tiên admin_pass_hash nếu đã đặt bằng set-admin."""
    ok_user = hmac.compare_digest(user.encode(), str(cfg["admin_user"]).encode())
    if cfg.get("admin_pass_hash"):
        salt, h = cfg["admin_pass_hash"].split("$")
        ok_pw = hmac.compare_digest(hash_pw(pw, salt).split("$")[1], h)
    else:
        ok_pw = hmac.compare_digest(pw.encode(), str(cfg["admin_pass"]).encode())
    return ok_user and ok_pw


def cmd_set_admin(args, cfg):
    import getpass
    user = input(f"Tên admin [{cfg['admin_user']}]: ").strip() or cfg["admin_user"]
    pw = getpass.getpass("Mật khẩu mới (>= 6 ký tự): ")
    if len(pw) < 6 or pw != getpass.getpass("Nhập lại: "):
        sys.exit("Mật khẩu quá ngắn hoặc không khớp")
    raw = {}
    if os.path.exists(CONFIG_PATH):
        with open(CONFIG_PATH, encoding="utf-8") as f:
            raw = json.load(f)
    raw["admin_user"] = user
    raw["admin_pass_hash"] = hash_pw(pw)
    raw.pop("admin_pass", None)
    with open(CONFIG_PATH, "w", encoding="utf-8") as f:
        json.dump(raw, f, indent=2, ensure_ascii=False)
    print("Đã lưu tài khoản admin mới (mật khẩu được băm, không lưu chữ thường).")


def log(msg):
    print(time.strftime("%H:%M:%S"), msg, flush=True)


def load_config():
    cfg = dict(DEFAULT_CONFIG)
    if os.path.exists(CONFIG_PATH):
        with open(CONFIG_PATH, encoding="utf-8") as f:
            cfg.update(json.load(f))
    return cfg


# ----------------------------------------------------------------- AI
class FaceAI:
    def __init__(self, cfg):
        for p in (DET_MODEL, REC_MODEL):
            if not os.path.exists(p):
                sys.exit(f"Thiếu mô hình {p}. Chạy: python download_models.py")
        self.cfg = cfg
        self.det = cv2.FaceDetectorYN.create(DET_MODEL, "", (320, 320), cfg["det_score"], 0.3, 5000)
        self.rec = cv2.FaceRecognizerSF.create(REC_MODEL, "")
        self.db = {}
        if os.path.exists(DB_PATH):
            with open(DB_PATH, encoding="utf-8") as f:
                raw = json.load(f)["people"]
            self.db = {n: [np.array(v, dtype=np.float32).reshape(1, -1) for v in vs] for n, vs in raw.items()}

    def detect(self, img):
        """Trả về danh sách khuôn mặt (mỗi mặt: mảng 15 số của YuNet), mặt to nhất đứng đầu."""
        h, w = img.shape[:2]
        self.det.setInputSize((w, h))
        _, faces = self.det.detect(img)
        if faces is None:
            return []
        faces = [f for f in faces if min(f[2], f[3]) >= self.cfg["min_face_px"]]
        return sorted(faces, key=lambda f: f[2] * f[3], reverse=True)

    def embed(self, img, face):
        aligned = self.rec.alignCrop(img, face)     # xoay thẳng mặt theo 5 điểm mốc, cắt 112x112
        return self.rec.feature(aligned)

    def identify(self, feat):
        """So với mọi khuôn mặt đã học, trả về (tên, điểm cosine) hoặc ("unknown", điểm cao nhất)."""
        best_name, best = "unknown", -1.0
        for name, feats in self.db.items():
            s = max(self.rec.match(feat, f, cv2.FaceRecognizerSF_FR_COSINE) for f in feats)
            if s > best:
                best_name, best = name, s
        if best < self.cfg["threshold"]:
            return "unknown", best
        return best_name, best

    def annotate(self, img, face, label, score):
        x, y, w, h = [int(v) for v in face[:4]]
        color = (80, 200, 120) if label != "unknown" else (60, 60, 230)
        cv2.rectangle(img, (x, y), (x + w, y + h), color, 2)
        text = f"{label if label != 'unknown' else 'Nguoi la'} {score:.2f}"
        cv2.putText(img, text, (x, max(18, y - 8)), cv2.FONT_HERSHEY_SIMPLEX, 0.6, color, 2)
        for i in range(5):
            cv2.circle(img, (int(face[4 + 2 * i]), int(face[5 + 2 * i])), 2, (255, 200, 0), -1)
        return img


# ----------------------------------------------------------------- camera + khóa
def grab(cfg):
    r = requests.get(cfg["cam_url"] + "/capture", params={"key": cfg["cam_key"]}, timeout=4)
    r.raise_for_status()
    img = cv2.imdecode(np.frombuffer(r.content, np.uint8), cv2.IMREAD_COLOR)
    if img is None:
        raise ValueError("ảnh hỏng")
    return img


def sign(secret, nonce, event, name):
    msg = f"{nonce}|{event}|{name}".encode()
    return hmac.new(secret.encode(), msg, hashlib.sha256).hexdigest()


def report(cfg, event, name, score):
    """Xin nonce dùng 1 lần, ký HMAC rồi gửi kết quả cho khóa."""
    nonce = requests.get(cfg["lock_url"] + "/face/nonce", timeout=3).json()["nonce"]
    data = {"event": event, "name": name, "score": f"{score:.2f}",
            "sig": sign(cfg["lock_secret"], nonce, event, name)}
    r = requests.post(cfg["lock_url"] + "/face", data=data, timeout=3).json()
    log(f"-> khóa: {event} {name} {score:.2f} | {r.get('msg')}")
    return r


# ----------------------------------------------------------------- lệnh
def save_db(people):
    out = {"model": "sface_2021dec", "people": {n: [f.flatten().round(6).tolist() for f in fs] for n, fs in people.items()}}
    with open(DB_PATH, "w", encoding="utf-8") as f:
        json.dump(out, f)


def cmd_enroll(args, cfg):
    ai = FaceAI(cfg)
    people = {}
    for d in sorted(glob.glob(os.path.join(HERE, "faces", "*"))):
        name = os.path.basename(d)
        if not os.path.isdir(d):
            continue
        if not NAME_RE.match(name):
            log(f"Bỏ qua thư mục '{name}': tên chỉ dùng chữ không dấu, số, khoảng trắng, _ - . (tối đa 24 ký tự)")
            continue
        feats = []
        for p in sorted(glob.glob(os.path.join(d, "*"))):
            img = cv2.imread(p)
            if img is None:
                continue
            faces = ai.detect(img)
            if not faces:
                log(f"  {name}: không thấy mặt trong {os.path.basename(p)}")
                continue
            feats.append(ai.embed(img, faces[0]))
        if feats:
            people[name] = feats
            log(f"{name}: học {len(feats)} ảnh")
    if not people:
        sys.exit("Chưa học được ai. Đặt ảnh vào faces/<Tên>/anh1.jpg ...")
    save_db(people)
    log(f"Đã lưu {DB_PATH}: {len(people)} người")


def cmd_enroll_cam(args, cfg):
    if not NAME_RE.match(args.name):
        sys.exit("Tên chỉ dùng chữ không dấu, số, khoảng trắng, _ - . (tối đa 24 ký tự)")
    d = os.path.join(HERE, "faces", args.name)
    os.makedirs(d, exist_ok=True)
    ai = FaceAI(cfg)
    got = 0
    log(f"Nhìn thẳng vào camera, xoay nhẹ đầu sang trái/phải. Cần {args.count} ảnh.")
    while got < args.count:
        try:
            img = grab(cfg)
        except Exception as e:
            log(f"Không lấy được ảnh: {e}")
            time.sleep(1)
            continue
        if ai.detect(img):
            got += 1
            cv2.imwrite(os.path.join(d, f"cam_{int(time.time() * 1000)}.jpg"), img)
            log(f"  {got}/{args.count}")
        time.sleep(0.6)
    cmd_enroll(args, cfg)


def cmd_check(args, cfg):
    ai = FaceAI(cfg)
    img = cv2.imread(args.image)
    if img is None:
        sys.exit("Không đọc được ảnh")
    faces = ai.detect(img)
    if not faces:
        print("Không thấy khuôn mặt")
        return
    for f in faces:
        label, score = ai.identify(ai.embed(img, f))
        print(f"{label}\t{score:.3f}\tkhung={[int(v) for v in f[:4]]}")
        ai.annotate(img, f, label, score)
    out = os.path.splitext(args.image)[0] + "_ketqua.jpg"
    cv2.imwrite(out, img)
    print("Ảnh kết quả:", out)


def cmd_run(args, cfg):
    ai = FaceAI(cfg)
    if not ai.db:
        sys.exit("Chưa học khuôn mặt nào. Chạy enroll trước.")
    log(f"Đã học: {', '.join(ai.db)}. Camera {cfg['cam_url']} -> khóa {cfg['lock_url']}")
    streak_label, streak = None, 0
    last_sent = {}           # nhãn -> thời điểm báo gần nhất
    last_ping = 0
    show = args.show
    while True:
        now = time.time()
        if now - last_ping >= cfg["ping_s"]:
            try:
                requests.get(cfg["lock_url"] + "/face/ping", timeout=2)
            except Exception as e:
                log(f"Không liên lạc được khóa: {e}")
            last_ping = now
        try:
            img = grab(cfg)
        except Exception as e:
            log(f"Không lấy được ảnh camera: {e}")
            time.sleep(2)
            continue

        faces = ai.detect(img)
        if not faces:
            streak_label, streak = None, 0
        else:
            label, score = ai.identify(ai.embed(img, faces[0]))
            streak = streak + 1 if label == streak_label else 1
            streak_label = label
            need = cfg["unknown_frames"] if label == "unknown" else cfg["confirm_frames"]
            if streak >= need and now - last_sent.get(label, 0) >= cfg["cooldown_s"]:
                try:
                    report(cfg, "unknown" if label == "unknown" else "match", label, score)
                    last_sent[label] = now
                except Exception as e:
                    log(f"Gửi kết quả cho khóa lỗi: {e}")
                streak = 0
            if show or args.save_dir:
                ai.annotate(img, faces[0], label, score)

        if args.save_dir:
            os.makedirs(args.save_dir, exist_ok=True)
            cv2.imwrite(os.path.join(args.save_dir, "latest.jpg"), img)
        if show:
            try:
                cv2.imshow("SmartLock AI", img)
                if cv2.waitKey(1) & 0xFF == ord("q"):
                    break
            except cv2.error:
                log("Không mở được cửa sổ (bản opencv-headless). Bỏ --show.")
                show = False
        time.sleep(cfg["interval_s"])


# ----------------------------------------------------------------- serve: quét theo yêu cầu + trang nạp mặt
def scan_once(ai, cfg):
    """Một lần quét: chụp tối đa scan_max_frames ảnh, trả về (event, name, score).
    event = match | unknown | noface. Chỉ mở cửa (match) khi cùng một người trong scan_votes ảnh."""
    votes, best_score, seen_face, unknown = {}, {}, 0, 0
    for i in range(cfg["scan_max_frames"]):
        try:
            img = grab(cfg)
        except Exception as e:
            log(f"Không lấy được ảnh camera: {e}")
            time.sleep(cfg["scan_gap_s"])
            continue
        faces = ai.detect(img)
        if faces:
            seen_face += 1
            label, score = ai.identify(ai.embed(img, faces[0]))
            log(f"  ảnh {i + 1}: {label} {score:.2f}")
            if label == "unknown":
                unknown += 1
            else:
                votes[label] = votes.get(label, 0) + 1
                best_score[label] = max(best_score.get(label, 0), score)
                if votes[label] >= cfg["scan_votes"]:
                    return "match", label, best_score[label]
            if unknown >= cfg["scan_votes"] + 1:      # đã rõ là người lạ, khỏi chụp thêm
                break
        time.sleep(cfg["scan_gap_s"])
    if seen_face == 0:
        return "noface", "none", 0.0
    return "unknown", "unknown", max([0.0] + list(best_score.values()))


def valid_name(n):
    return bool(NAME_RE.match(n)) and n.strip() == n


def shrink(img, max_px):
    h, w = img.shape[:2]
    m = max(h, w)
    if m <= max_px:
        return img
    k = max_px / m
    return cv2.resize(img, (int(w * k), int(h * k)), interpolation=cv2.INTER_AREA)


def add_faces(ai, name, imgs, cfg):
    """Học khuôn mặt từ danh sách ảnh (mỗi ảnh lấy mặt to nhất). Trả về (số ảnh học được, số ảnh bỏ)."""
    d = os.path.join(HERE, "faces", name)
    os.makedirs(d, exist_ok=True)
    feats, skipped = [], 0
    for img in imgs:
        img = shrink(img, cfg["max_upload_px"])
        faces = ai.detect(img)
        if not faces:
            skipped += 1
            continue
        feats.append(ai.embed(img, faces[0]))
        cv2.imwrite(os.path.join(d, f"web_{int(time.time() * 1000)}_{len(feats)}.jpg"), img)
    if feats:
        ai.db.setdefault(name, []).extend(feats)
        save_db(ai.db)
    return len(feats), skipped


def cmd_serve(args, cfg):
    import threading
    from flask import Flask, jsonify, request, send_file, redirect, session
    ai = FaceAI(cfg)
    ai_lock = threading.Lock()          # mô hình OpenCV không an toàn khi gọi từ nhiều luồng
    app = Flask(__name__)
    app.config["MAX_CONTENT_LENGTH"] = 40 * 1024 * 1024
    app.secret_key = os.urandom(32)       # đổi mỗi lần chạy lại: mọi phiên cũ mất hiệu lực
    app.config["SESSION_COOKIE_HTTPONLY"] = True
    app.config["SESSION_COOKIE_SAMESITE"] = "Strict"
    state = {"scan_done": 0, "last": "", "busy": False}
    login_fail = {"n": 0, "until": 0.0}

    def is_admin():
        return session.get("admin") and time.time() - session.get("t", 0) < cfg["admin_session_s"]

    @app.before_request
    def guard():
        """Chỉ admin đã đăng nhập mới vào được trang nạp mặt và các API thêm/xóa/liệt kê người."""
        pth = request.path
        if pth.startswith("/api/people") or pth.startswith("/api/enroll"):
            if not is_admin():
                return jsonify(ok=False, auth=False, msg="Cần đăng nhập admin"), 401

    @app.get("/")
    def home():
        return redirect("/enroll")

    @app.get("/login")
    def login_page():
        return send_file(os.path.join(HERE, "templates", "login.html"))

    @app.post("/api/login")
    def api_login():
        now = time.time()
        if now < login_fail["until"]:
            return jsonify(ok=False, msg=f"Sai quá nhiều lần, thử lại sau {int(login_fail['until'] - now)} giây"), 429
        d = request.get_json(silent=True) or {}
        if check_pw(cfg, str(d.get("user", "")), str(d.get("pass", ""))):
            login_fail["n"] = 0
            session["admin"], session["t"] = True, now
            log("Admin đăng nhập")
            return jsonify(ok=True)
        login_fail["n"] += 1
        log(f"Đăng nhập admin SAI ({login_fail['n']}/{cfg['login_max_fails']})")
        if login_fail["n"] >= cfg["login_max_fails"]:
            login_fail["n"], login_fail["until"] = 0, now + cfg["login_lock_s"]
        return jsonify(ok=False, msg="Sai tài khoản hoặc mật khẩu"), 401

    @app.post("/api/logout")
    def api_logout():
        session.clear()
        return jsonify(ok=True)

    @app.get("/enroll")
    def page():
        if not is_admin():
            return redirect("/login")
        return send_file(os.path.join(HERE, "templates", "enroll.html"))

    @app.get("/api/people")
    def people():
        return jsonify(people=[{"name": n, "photos": len(f)} for n, f in sorted(ai.db.items())])

    @app.post("/api/enroll/upload")
    def enroll_upload():
        name = request.form.get("name", "").strip()
        if not valid_name(name):
            return jsonify(ok=False, msg="Tên chỉ dùng chữ không dấu, số, khoảng trắng, _ - . (tối đa 24 ký tự)")
        imgs = []
        for f in request.files.getlist("photos"):
            img = cv2.imdecode(np.frombuffer(f.read(), np.uint8), cv2.IMREAD_COLOR)
            if img is not None:
                imgs.append(img)
        if not imgs:
            return jsonify(ok=False, msg="Không đọc được ảnh nào")
        with ai_lock:
            got, skipped = add_faces(ai, name, imgs, cfg)
        if not got:
            return jsonify(ok=False, msg=f"Không thấy mặt nào rõ (mặt phải rộng ≥ {cfg['min_face_px']} px, nhìn thẳng, đủ sáng)")
        log(f"Nạp mặt '{name}': học {got} ảnh, bỏ {skipped}")
        return jsonify(ok=True, msg=f"Đã học {got} ảnh cho {name}" + (f" (bỏ {skipped} ảnh không thấy mặt)" if skipped else ""))

    @app.post("/api/enroll/cam")
    def enroll_cam():
        name = (request.get_json(silent=True) or {}).get("name", "").strip()
        if not valid_name(name):
            return jsonify(ok=False, msg="Tên chỉ dùng chữ không dấu, số, khoảng trắng, _ - . (tối đa 24 ký tự)")
        imgs, tries = [], 0
        while len(imgs) < 10 and tries < 25:
            tries += 1
            try:
                img = grab(cfg)
            except Exception as e:
                time.sleep(0.5)
                continue
            with ai_lock:
                ok = bool(ai.detect(img))
            if ok:
                imgs.append(img)
            time.sleep(0.5)
        if not imgs:
            return jsonify(ok=False, msg="Camera không thấy mặt (hoặc không lấy được ảnh). Kiểm tra camera và đứng gần hơn.")
        with ai_lock:
            got, _ = add_faces(ai, name, imgs, cfg)
        log(f"Nạp mặt '{name}' từ camera: {got} ảnh")
        return jsonify(ok=True, msg=f"Đã học {got} ảnh từ camera cho {name}")

    @app.delete("/api/people/<name>")
    def delete_person(name):
        if not valid_name(name) or name not in ai.db:
            return jsonify(ok=False, msg="Không có người này")
        with ai_lock:
            ai.db.pop(name, None)
            save_db(ai.db)
        d = os.path.join(HERE, "faces", name)
        if os.path.isdir(d):
            for fn in glob.glob(os.path.join(d, "*")):
                os.remove(fn)
            os.rmdir(d)
        log(f"Đã xóa '{name}'")
        return jsonify(ok=True, msg=f"Đã xóa {name}")

    def poll_lock():
        """Hỏi khóa mỗi poll_s giây. Chỉ khi khóa báo scan>0 mới chụp ảnh và nhận diện."""
        warned = 0
        while True:
            time.sleep(cfg["poll_s"])
            try:
                j = requests.get(cfg["lock_url"] + "/face/ping", timeout=2).json()
            except Exception as e:
                if time.time() - warned > 15:
                    warned = time.time()
                    log(f"Không liên lạc được khóa: {e}")
                continue
            scan = int(j.get("scan", 0) or 0)
            if scan <= 0 or scan == state["scan_done"]:
                continue
            state["scan_done"] = scan
            log(f"Khóa yêu cầu quét #{scan}")
            try:
                with ai_lock:
                    event, name, score = scan_once(ai, cfg)
                log(f"Kết quả: {event} {name} {score:.2f}")
                report(cfg, event, name, score)
            except Exception as e:
                log(f"Quét lỗi: {e}")

    if not ai.db:
        log("Chưa có ai trong cơ sở dữ liệu: mở trang nạp mặt để thêm.")
    threading.Thread(target=poll_lock, daemon=True).start()
    port = args.port or cfg["web_port"]
    log(f"Trang nạp mặt: http://<IP máy này>:{port}/enroll  (camera {cfg['cam_url']} · khóa {cfg['lock_url']})")
    app.run(host=args.host, port=port, threaded=True)


def main():
    ap = argparse.ArgumentParser(description="Máy chủ AI nhận diện khuôn mặt cho SmartLock")
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("set-admin", help="đặt tài khoản / mật khẩu admin (bắt buộc để thêm mặt)")
    sub.add_parser("enroll", help="học khuôn mặt từ faces/<Tên>/*.jpg")
    p = sub.add_parser("enroll-cam", help="chụp ảnh từ ESP32-CAM để học")
    p.add_argument("--name", required=True)
    p.add_argument("--count", type=int, default=15)
    p = sub.add_parser("check", help="nhận diện 1 ảnh")
    p.add_argument("image")
    p = sub.add_parser("serve", help="trang nạp mặt + quét theo yêu cầu của khóa (khuyên dùng)")
    p.add_argument("--host", default="0.0.0.0")
    p.add_argument("--port", type=int, default=0)
    p = sub.add_parser("run", help="chạy liên tục (kiểu cũ, luôn lấy ảnh)")
    p.add_argument("--show", action="store_true", help="mở cửa sổ xem camera có khung nhận diện")
    p.add_argument("--save-dir", help="lưu ảnh mới nhất có khung vào thư mục này")
    args = ap.parse_args()
    cfg = load_config()
    {"enroll": cmd_enroll, "enroll-cam": cmd_enroll_cam, "check": cmd_check, "run": cmd_run, "serve": cmd_serve, "set-admin": cmd_set_admin}[args.cmd](args, cfg)


if __name__ == "__main__":
    main()
