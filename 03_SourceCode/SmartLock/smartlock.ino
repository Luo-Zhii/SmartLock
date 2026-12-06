/*
 * KHÓA CỬA THÔNG MINH CÓ CAMERA AI (ESP32 + ESP32-CAM) - BẢN CẢI TIẾN (FINAL)
 *   - ESP32-CAM    : mắt của khóa (file SmartLockCam.ino) - hình trực tiếp trước cửa trên web,
 *                    ảnh cho máy chủ AI nhận diện khuôn mặt, tự chụp ẢNH SỰ KIỆN khi có người lạ,
 *                    sai PIN, báo động, có người trước cửa, mở cửa
 *   - Máy chủ AI   : nhận diện mặt (YuNet + SFace), người quen -> mở cửa, người lạ -> báo động
 *   - Relay kênh 1 : chốt khóa cửa (relay đóng = mở khóa)
 *   - Relay kênh 2 : đầu ra báo động (bật trong lúc báo động)
 *   - LED xanh     : đã mở khóa / nháy khi nhập đúng PIN
 *   - LED đỏ       : đang khóa / nháy khi sai PIN / nháy nhanh khi báo động
 *   - CÒI (buzzer) : kêu ngắt quãng khi báo động
 *   - 2 nút nhấn   : EXIT mở từ trong nhà, LOCK khóa ngay + tắt báo động
 *   - PIR HC-SR501 : chỉ ĐÁNH THỨC camera (yêu cầu quét mặt), KHÔNG tự báo động
 *   - BÁO ĐỘNG     : chỉ khi SAI PIN quá số lần cho phép hoặc camera AI thấy MẶT SAI (người lạ)
 *                    (còi + LED đỏ nháy nhanh + relay 2)
 *   - Màn hình: hiển thị trên WEB, trang /screen dùng cho điện thoại / tablet gắn ở cửa
 *
 * Cải tiến so với bản lần 1:
 *   1. PIN không còn lưu dạng chữ thường: chỉ lưu SHA-256(salt + PIN) lặp 1000 vòng
 *   2. Sai PIN ở /changepin cũng bị tính vào số lần sai (trước đây dò PIN qua đây không bị chặn)
 *   3. Số lần sai và trạng thái tạm khóa lưu vào flash: rút điện không xóa được
 *   4. Tạm khóa tăng dần 30s → 60s → 120s → 240s → 480s
 *   5. Từ chối PIN yếu (0000, 1111, 1234, 4321...) và cảnh báo khi còn dùng PIN mặc định
 *   6. Nháy LED không dùng delay(): web không bị treo trong lúc nháy
 *   7. Chuỗi JSON được escape, nhật ký hiển thị bằng textContent (chống chèn HTML)
 *   8. Lệnh qua Serial Monitor (pin / lock / doipin / status) để thử khi không mở được web (Wokwi)
 *   9. AI NHẬN DIỆN KHUÔN MẶT qua ESP32-CAM:
 *        ESP32-CAM (file SmartLockCam.ino) vào WiFi của khóa, máy chủ AI (ai_server/face_ai.py)
 *        lấy ảnh, nhận diện mặt bằng YuNet + SFace rồi báo về khóa qua /face.
 *        Khóa chỉ tin kết quả có chữ ký HMAC-SHA256(FACE_SECRET, nonce|event|name),
 *        nonce do khóa cấp, dùng 1 lần, hết hạn sau 10 giây (chống giả mạo + phát lại).
 *        Người quen -> mở khóa (hoặc chế độ 2 lớp: mặt + PIN). Người lạ 3 lần / 60 giây -> báo động.
 *
 * "GND phụ": mỗi LED / nút nhấn / PIR được nối vào một GPIO đặt mức LOW
 * để làm chân GND riêng (chỉ dùng cho tải dòng nhỏ < 20mA).
 * Còi và relay nối thẳng vào chân GND thật của ESP32 (tải lớn hơn).
 *
 * Không cần cài thêm thư viện. Board: ESP32 Dev Module
 */

// Bản mô phỏng Wokwi: bỏ dấu // ở dòng dưới (file wokwi/sketch.ino đã bật sẵn).
// Khi bật: vào mạng Wokwi-GUEST thay vì tự phát WiFi, PIR chỉ chờ 5 giây, có lệnh "face" giả lập camera AI.
// #define WOKWI_SIM

#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include "esp_random.h"
#include "mbedtls/sha256.h"
#include "mbedtls/md.h"

// ===== WiFi do ESP32 tự phát =====
const char* AP_SSID = "SmartLock-ESP32";
const char* AP_PASS = "12345678";  // tối thiểu 8 ký tự

// ===== Chân kết nối (nhãn in trên board trong ngoặc) =====
const int PIN_RELAY_LOCK  = 26;  // (D26) Relay IN1
const int PIN_RELAY_ALARM = 27;  // (D27) Relay IN2
const int PIN_LED_RED     = 23;  // (D23) LED đỏ (+) qua 220Ω
const int PIN_LED_GREEN   = 18;  // (D18) LED xanh (+) qua 220Ω
const int PIN_BUZZER      = 25;  // (D25) Còi (+)
const int PIN_BTN_EXIT    = 32;  // (D32) Nút EXIT
const int PIN_BTN_LOCK    = 13;  // (D13) Nút LOCK
const int PIN_PIR         = 35;  // (D35) OUT cảm biến PIR

// GND phụ: các chân này luôn ở mức LOW
const int GND_PINS[] = {
  22,  // (D22) LED đỏ (−)
  19,  // (D19) LED xanh (−)
  33,  // (D33) Nút EXIT
  14,  // (D14) Nút LOCK
  4,   // (D4)  PIR GND
};

#ifdef WOKWI_SIM
// Wokwi không có camera: 3 nút giả lập kết quả AI Cam (nối thẳng GPIO - GND, bấm = mức LOW)
const int PIN_SIM_AI_MATCH   = 17;  // AI Cam: nhận ra người quen -> mở cửa
const int PIN_SIM_AI_UNKNOWN = 16;  // AI Cam: mặt lạ -> báo động
const int PIN_SIM_AI_NOFACE  = 21;  // AI Cam: không thấy mặt -> không làm gì
#endif

const bool RELAY_ACTIVE_LOW = true;   // đa số module relay kích mức LOW
const bool USE_PIR          = true;   // đổi thành false nếu không lắp PIR
const bool DEBUG_PIR        = false;  // true: in trạng thái PIR ra Serial mỗi 500ms

// ===== Thông số =====
const char* DEFAULT_PIN = "1234";
const int MAX_FAILS                  = 3;
const unsigned long LOCKOUT_MS       = 30000;  // lần tạm khóa đầu tiên
const int LOCKOUT_MAX_DOUBLINGS      = 4;      // 30s → 60s → 120s → 240s → 480s (tối đa)
const unsigned long AUTO_LOCK_MS     = 5000;
const unsigned long ALARM_MS         = 15000;
const unsigned long SCREEN_MSG_MS    = 4000;
// PIR chỉ đánh thức camera (quét mặt), không báo động; chống nhiễu bằng SCAN_COOLDOWN_MS
#ifdef WOKWI_SIM
const unsigned long PIR_WARMUP_MS    = 5000;   // Wokwi: PIR ảo không cần chờ lâu
#else
const unsigned long PIR_WARMUP_MS    = 30000;  // bỏ qua PIR 30 giây đầu cho cảm biến thật ổn định
#endif
const int BUZZER_FREQ                = 2000;   // Hz

// ===== Băm PIN =====
const int SALT_LEN        = 16;
const int HASH_LEN        = 32;
const int PIN_HASH_ROUNDS = 1000;

// ===== AI nhận diện khuôn mặt (ESP32-CAM + máy chủ AI) =====
const bool USE_FACE_AI    = true;   // false: tắt hẳn đường /face
// Chuỗi bí mật dùng chung với máy chủ AI (ai_server/config: LOCK_SECRET). ĐỔI trước khi dùng thật.
const char* FACE_SECRET   = "nhom08-doi-chuoi-bi-mat-nay";
// false: nhận diện đúng mặt là mở khóa luôn
// true : chế độ 2 lớp, nhận diện đúng mặt rồi phải nhập đúng PIN trong FACE_2FA_WINDOW_MS
const bool FACE_2FA       = false;
const unsigned long FACE_2FA_WINDOW_MS   = 30000;
const unsigned long FACE_NONCE_TTL_MS    = 10000;  // nonce chỉ sống 10 giây
const unsigned long AI_OFFLINE_MS        = 15000;  // quá thời gian này không nghe máy chủ AI -> "mất kết nối"
// Báo động đến từ KẾT QUẢ QUÉT MẶT (không phải từ PIR): có mặt nhưng không khớp ai đã nạp
const int FACE_UNKNOWN_ALARM             = 1;      // số lần quét sai mặt để báo động (1 = sai là báo ngay)
const unsigned long FACE_UNKNOWN_WINDOW_MS = 60000;  // đếm trong cửa sổ 60 giây
// Quét mặt theo yêu cầu: PIR (hoặc nút trên web) chỉ BẬT camera kiểm tra, AI chỉ xử lý khi có yêu cầu
const unsigned long SCAN_TTL_MS      = 15000;   // yêu cầu quét hết hạn sau 15 giây nếu máy AI không trả lời
const unsigned long SCAN_COOLDOWN_MS = 8000;    // tối thiểu 8 giây giữa 2 lần quét (chống PIR nhiễu)
const unsigned long SCAN_SHOW_MS     = 12000;   // kết quả quét hiện trên web trong 12 giây
const int AI_WEB_PORT                = 8080;    // cổng trang nạp mặt của máy chủ AI

WebServer server(80);
Preferences prefs;

// ===== Trạng thái =====
uint8_t pinSalt[SALT_LEN];
uint8_t pinHash[HASH_LEN];
bool usingDefaultPin = false;

bool isLocked = true;
unsigned long unlockedAt = 0;
int failCount = 0;
int lockLevel = 0;               // số lần đã bị tạm khóa liên tiếp
bool lockedOut = false;
unsigned long lockoutStart = 0;
unsigned long lockoutDuration = LOCKOUT_MS;
bool alarmOn = false;
unsigned long alarmStart = 0;
bool motion = false;
unsigned long motionWindowStart = 0;
int motionCount = 0;
bool pirLast = false;            // lần đọc PIR trước đó (để bắt đúng sườn LOW->HIGH)
bool buzzerOn = false;

enum FlashKind { FLASH_NONE, FLASH_OK, FLASH_FAIL };
FlashKind flashKind = FLASH_NONE;
unsigned long flashStart = 0;

String screenMsg;
unsigned long screenMsgAt = 0;

// AI khuôn mặt
char faceNonce[33] = "";          // nonce đang chờ (32 ký tự hex), rỗng = không có
unsigned long faceNonceAt = 0;
unsigned long aiSeenAt = 0;       // lần cuối máy chủ AI liên lạc (0 = chưa bao giờ)
String faceLast = "";             // sự kiện gần nhất, vd "Duy" / "Người lạ"
unsigned long faceLastAt = 0;
String faceOkName = "";           // chế độ 2 lớp: tên vừa nhận diện
unsigned long faceOkUntil = 0;
int unknownCount = 0;
unsigned long unknownWindowStart = 0;
// Quét mặt theo yêu cầu
long scanId = 0;                  // số yêu cầu quét hiện tại
unsigned long scanAt = 0;         // lúc tạo yêu cầu
unsigned long scanDoneAt = 0;     // lúc có kết quả
unsigned long lastScanReq = 0;
unsigned long lastScanWarn = 0;
String scanState = "idle";        // idle | waiting | ok | fail | noface
String scanName = "";             // tên người vừa nhận ra
IPAddress aiIp;                   // IP máy chủ AI (để web hiện đường dẫn nạp mặt)
unsigned long motionAt = 0;

struct Button {
  int pin;
  bool stable;              // trạng thái đã xác nhận (HIGH = nhả, LOW = bấm)
  bool raw;                 // lần đọc gần nhất
  unsigned long rawAt;      // thời điểm tín hiệu đổi lần cuối
};
Button btnExit = {PIN_BTN_EXIT, HIGH, HIGH, 0};
Button btnLock = {PIN_BTN_LOCK, HIGH, HIGH, 0};
const unsigned long DEBOUNCE_MS = 50;

// ===== ESP32-CAM =====
// Camera vào WiFi của khóa với IP cố định, cứ 0.5 giây gọi GET /cam/poll để nhận lệnh chụp ảnh sự kiện.
// Trình duyệt lấy hình trực tiếp / ảnh sự kiện thẳng từ camera (khóa không phải chuyển ảnh).
const char* CAM_URL = "http://192.168.4.50";
const char* CAM_KEY = "nhom08-cam-key";       // giống CAM_KEY trong SmartLockCam.ino
const unsigned long CAM_OFFLINE_MS = 5000;    // quá 5 giây camera không hỏi -> "mất kết nối"
const unsigned long SNAP_FRESH_MS  = 3000;    // lệnh chụp cũ hơn 3 giây thì bỏ (ảnh không còn đúng lúc)
const int SNAP_MAX = 6;                       // giữ 6 ảnh sự kiện gần nhất trên trang web
struct Snap { unsigned long id; String tag; unsigned long at; };
Snap snaps[SNAP_MAX];                         // mới nhất ở đầu
int snapCount = 0;
unsigned long snapSeq = 0;
unsigned long camSeenAt = 0;                  // lần cuối camera hỏi khóa (0 = chưa bao giờ)

// ===== Nhật ký sự kiện (8 dòng gần nhất) =====
const int LOG_SIZE = 8;
String logs[LOG_SIZE];
int logCount = 0;

extern const char PAGE_HTML[] PROGMEM;

// ================= TIỆN ÍCH =================
String uptimeStr() {
  unsigned long s = millis() / 1000;
  char buf[16];
  snprintf(buf, sizeof(buf), "%02lu:%02lu:%02lu", s / 3600, (s / 60) % 60, s % 60);
  return buf;
}

void addLog(const String& msg) {
  for (int i = LOG_SIZE - 1; i > 0; i--) logs[i] = logs[i - 1];
  logs[0] = uptimeStr() + " " + msg;
  if (logCount < LOG_SIZE) logCount++;
  Serial.println(logs[0]);
}

// Yêu cầu ESP32-CAM chụp 1 ảnh sự kiện. tag: pir | bao-dong | nguoi-la | sai-pin | mo-pin | mat-<Tên>
void requestSnap(const String& tag) {
  for (int i = (snapCount < SNAP_MAX ? snapCount : SNAP_MAX - 1); i > 0; i--) snaps[i] = snaps[i - 1];
  snaps[0].id = ++snapSeq;
  snaps[0].tag = tag;
  snaps[0].at = millis();
  if (snapCount < SNAP_MAX) snapCount++;
}

// Bật camera kiểm tra mặt. Chỉ khi cửa đang khóa, máy AI đang chạy và hết thời gian chờ giữa 2 lần quét.
bool aiOnline();
bool requestScan() {
  if (!USE_FACE_AI || !isLocked) return false;
  unsigned long now = millis();
  if (!aiOnline()) {
    if (now - lastScanWarn > 10000) { lastScanWarn = now; addLog("Quét mặt: máy chủ AI chưa kết nối"); }
    return false;
  }
  if (lastScanReq && now - lastScanReq < SCAN_COOLDOWN_MS) return false;
  lastScanReq = now;
  scanId++;
  scanAt = now;
  scanState = "waiting";
  scanName = "";
  addLog("Quét mặt: bật camera kiểm tra #" + String(scanId));
  return true;
}

bool camOnline() {
  return camSeenAt != 0 && millis() - camSeenAt < CAM_OFFLINE_MS;
}

// Thông báo ngắn hiện trên màn hình web trong vài giây
void showMsg(const String& m) {
  screenMsg = m;
  screenMsgAt = millis();
}

// Đưa chuỗi vào JSON an toàn: thêm dấu nháy, escape " và \, bỏ ký tự điều khiển
String jsonStr(const String& s) {
  String o;
  o.reserve(s.length() + 2);
  o += '"';
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c < 0x20) o += ' ';
    else o += c;
  }
  o += '"';
  return o;
}

String jsonBool(bool v) {
  return v ? "true" : "false";
}

// ================= XỬ LÝ CHUỖI / BẢO MẬT =================
bool isValidPin(const String& p) {
  if (p.length() < 4 || p.length() > 8) return false;
  for (size_t i = 0; i < p.length(); i++) {
    if (!isDigit(p[i])) return false;
  }
  return true;
}

// PIN yếu: toàn một chữ số (0000), hoặc dãy tăng/giảm liên tiếp (1234, 4321, 345678)
bool isWeakPin(const String& p) {
  bool same = true, up = true, down = true;
  for (size_t i = 1; i < p.length(); i++) {
    if (p[i] != p[0])         same = false;
    if (p[i] != p[i - 1] + 1) up = false;
    if (p[i] != p[i - 1] - 1) down = false;
  }
  return same || up || down;
}

// So sánh thời gian cố định: luôn duyệt hết n byte, không thoát sớm khi gặp byte sai
bool safeEquals(const uint8_t* a, const uint8_t* b, size_t n) {
  uint8_t diff = 0;
  for (size_t i = 0; i < n; i++) diff |= a[i] ^ b[i];
  return diff == 0;
}

void sha256(const uint8_t* in, size_t len, uint8_t out[HASH_LEN]) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  mbedtls_sha256(in, len, out, 0);
#else
  mbedtls_sha256_ret(in, len, out, 0);
#endif
}

// hash = SHA-256(salt + PIN), sau đó băm lại (salt + hash) thêm 999 vòng
// Chỉ gọi với PIN đã qua isValidPin() (tối đa 8 ký tự)
void hashPin(const String& pin, const uint8_t salt[SALT_LEN], uint8_t out[HASH_LEN]) {
  uint8_t buf[SALT_LEN + HASH_LEN];
  memcpy(buf, salt, SALT_LEN);
  memcpy(buf + SALT_LEN, pin.c_str(), pin.length());
  sha256(buf, SALT_LEN + pin.length(), out);
  for (int i = 1; i < PIN_HASH_ROUNDS; i++) {
    memcpy(buf + SALT_LEN, out, HASH_LEN);
    sha256(buf, SALT_LEN + HASH_LEN, out);
  }
  memset(buf, 0, sizeof(buf));
}

bool checkPin(const String& pin) {
  uint8_t h[HASH_LEN];
  hashPin(pin, pinSalt, h);
  bool ok = safeEquals(h, pinHash, HASH_LEN);
  memset(h, 0, sizeof(h));
  return ok;
}

// Lưu PIN mới: tạo salt ngẫu nhiên mới, chỉ ghi salt + hash vào flash
void setPin(const String& pin) {
  esp_fill_random(pinSalt, SALT_LEN);
  hashPin(pin, pinSalt, pinHash);
  prefs.putBytes("salt", pinSalt, SALT_LEN);
  prefs.putBytes("hash", pinHash, HASH_LEN);
  if (prefs.isKey("pin")) prefs.remove("pin");   // xóa PIN dạng chữ thường của bản cũ
  usingDefaultPin = (pin == DEFAULT_PIN);
}

void loadPin() {
  if (prefs.getBytesLength("salt") == SALT_LEN && prefs.getBytesLength("hash") == HASH_LEN) {
    prefs.getBytes("salt", pinSalt, SALT_LEN);
    prefs.getBytes("hash", pinHash, HASH_LEN);
    usingDefaultPin = checkPin(DEFAULT_PIN);
  } else if (prefs.isKey("pin")) {
    // Board đã chạy bản lần 1: chuyển PIN cũ sang dạng băm rồi xóa bản chữ thường
    String old = prefs.getString("pin", DEFAULT_PIN);
    setPin(isValidPin(old) ? old : String(DEFAULT_PIN));
    addLog("Đã chuyển PIN cũ sang dạng băm");
  } else {
    setPin(DEFAULT_PIN);
  }
}

// ----- Đếm sai + tạm khóa (lưu vào flash để rút điện không xóa được) -----
void saveGuardState() {
  prefs.putUChar("fails", failCount);
  prefs.putUChar("lklv", lockLevel);
  prefs.putBool("lkon", lockedOut);
}

unsigned long lockoutMsForLevel(int level) {
  int shift = level > 1 ? level - 1 : 0;
  if (shift > LOCKOUT_MAX_DOUBLINGS) shift = LOCKOUT_MAX_DOUBLINGS;
  return LOCKOUT_MS << shift;
}

void beginLockout() {
  lockedOut = true;
  lockoutStart = millis();
  lockoutDuration = lockoutMsForLevel(lockLevel);
}

unsigned long lockoutRemainingSec() {
  if (!lockedOut) return 0;
  unsigned long elapsed = millis() - lockoutStart;
  if (elapsed >= lockoutDuration) {
    lockedOut = false;
    prefs.putBool("lkon", false);
    return 0;
  }
  return (lockoutDuration - elapsed) / 1000 + 1;
}

void resetFails() {
  if (failCount == 0 && lockLevel == 0) return;
  failCount = 0;
  lockLevel = 0;
  saveGuardState();
}

// ================= ĐIỀU KHIỂN PHẦN CỨNG =================
void setRelay(int pin, bool on) {
  digitalWrite(pin, (on ^ RELAY_ACTIVE_LOW) ? HIGH : LOW);
}

// Bật/tắt còi (dùng tone để chạy được cả còi chủ động, còi thụ động và Wokwi)
void setBuzzer(bool on) {
  if (on == buzzerOn) return;
  buzzerOn = on;
  if (on) tone(PIN_BUZZER, BUZZER_FREQ);
  else    noTone(PIN_BUZZER);
}

// Nháy LED 3 lần mà không chặn chương trình: updateLeds() tự vẽ theo millis()
void startFlash(FlashKind k) {
  flashKind = k;
  flashStart = millis();
}

void startAlarm(const String& reason) {
  if (!alarmOn) {
    addLog("BÁO ĐỘNG: " + reason);
    requestSnap("bao-dong");
  }
  alarmOn = true;
  alarmStart = millis();
  setRelay(PIN_RELAY_ALARM, true);
}

void stopAlarm() {
  if (!alarmOn) return;
  alarmOn = false;
  setRelay(PIN_RELAY_ALARM, false);
  setBuzzer(false);
  motion = false;
  motionCount = 0;
  motionWindowStart = 0;
  addLog("Tắt báo động");
}

void lockDoor(const String& source) {
  isLocked = true;
  setRelay(PIN_RELAY_LOCK, false);
  addLog("Khóa cửa (" + source + ")");
  showMsg("Đã khóa cửa");
}

void unlockDoor(const String& source) {
  isLocked = false;
  unlockedAt = millis();
  stopAlarm();
  setRelay(PIN_RELAY_LOCK, true);
  addLog("Mở khóa (" + source + ")");
  showMsg("Mời vào!");
}

// Ghi nhận 1 lần sai PIN (ở /unlock hoặc /changepin). Trả về thông báo cho web.
String registerFail(const String& where) {
  failCount++;
  addLog("Sai PIN lần " + String(failCount) + " (" + where + ")");
  requestSnap("sai-pin");
  startFlash(FLASH_FAIL);
  if (failCount >= MAX_FAILS) {
    failCount = 0;
    if (lockLevel < 250) lockLevel++;
    beginLockout();
    saveGuardState();
    showMsg("Sai PIN quá " + String(MAX_FAILS) + " lần!");
    startAlarm("sai PIN " + String(MAX_FAILS) + " lần");
    return "Sai " + String(MAX_FAILS) + " lần! Tạm khóa " + String(lockoutDuration / 1000) + "s";
  }
  saveGuardState();
  showMsg("Sai PIN! " + String(failCount) + "/" + String(MAX_FAILS));
  return "Sai PIN! Còn " + String(MAX_FAILS - failCount) + " lần thử";
}

// LED đỏ : báo động = nháy nhanh, tạm khóa = nháy chậm, đang khóa = sáng, đã mở = tắt
// LED xanh: sáng khi đã mở khóa
// Còi    : kêu ngắt quãng (bíp - bíp) khi báo động
// Hiệu ứng nháy 3 lần (PIN đúng/sai) được ưu tiên vẽ đè lên trong 0.5–0.7 giây
void updateLeds() {
  unsigned long t = millis();
  bool inLockout = lockoutRemainingSec() > 0;
  bool red;
  if (alarmOn) red = (t / 150) % 2;
  else if (inLockout) red = (t / 500) % 2;
  else red = isLocked;
  bool green = !isLocked;

  if (flashKind != FLASH_NONE) {
    unsigned long period = (flashKind == FLASH_OK) ? 80 : 120;
    unsigned long e = t - flashStart;
    if (e >= period * 6) {
      flashKind = FLASH_NONE;
    } else {
      bool on = (e / period) % 2 == 1;   // tắt - sáng - tắt - sáng - tắt - sáng
      if (flashKind == FLASH_OK) green = on;
      else red = on;
    }
  }

  digitalWrite(PIN_LED_RED, red);
  digitalWrite(PIN_LED_GREEN, green);
  setBuzzer(alarmOn && (t / 250) % 2 == 0);
}

// ================= CẢM BIẾN & NÚT NHẤN =================
void resetMotion() {
  motion = false;
  motionCount = 0;
  motionWindowStart = 0;
}

void readSensors() {
  if (!USE_PIR) return;

  bool m = digitalRead(PIN_PIR) == HIGH;

  // Chờ PIR ổn định sau khi khởi động
  if (millis() < PIR_WARMUP_MS) {
    pirLast = m;
    resetMotion();
    return;
  }

  // PIR chỉ làm một việc: có người (sườn LOW -> HIGH) thì bật camera quét mặt.
  // KHÔNG báo động ở đây: báo động đến từ kết quả quét mặt (applyFaceEvent).
  // Chống nhiễu: hai lần PIR phải cách nhau tối thiểu SCAN_COOLDOWN_MS mới được tính
  if (m && !pirLast && (motionAt == 0 || millis() - motionAt >= SCAN_COOLDOWN_MS)) {
    motion = true;
    motionAt = millis();
    addLog("PIR: có người trước cửa");
    if (isLocked) {
      requestSnap("pir");     // lưu ảnh người vừa đến
      requestScan();          // bật camera + AI kiểm tra mặt
    }
  }
  if (motion && !m && millis() - motionAt > 5000) motion = false;

  pirLast = m;
}

// Chống dội: tín hiệu phải GIỮ YÊN đủ DEBOUNCE_MS mới được tính.
// Xung nhiễu ngắn trên dây nút (ví dụ 5ms) không làm mở cửa.
bool pressed(Button& b) {
  bool now = digitalRead(b.pin);
  if (now != b.raw) {
    b.raw = now;
    b.rawAt = millis();
  }
  if (b.raw != b.stable && millis() - b.rawAt >= DEBOUNCE_MS) {
    b.stable = b.raw;
    return b.stable == LOW;
  }
  return false;
}

void handleButtons() {
  if (pressed(btnExit)) {
    unlockDoor("nút EXIT");
    startFlash(FLASH_OK);
  }
  if (pressed(btnLock)) {
    stopAlarm();
    lockDoor("nút LOCK");
  }
}

#ifdef WOKWI_SIM
String applyFaceEvent(const String& event, const String& name, const String& score);
// 3 nút giả lập AI Cam trên Wokwi (cạnh xuống + chống dội 250 ms)
void handleSimAiButtons() {
  aiSeenAt = millis();   // Wokwi: "máy chủ AI" luôn trực tuyến
  static const int pins[3] = {PIN_SIM_AI_MATCH, PIN_SIM_AI_UNKNOWN, PIN_SIM_AI_NOFACE};
  static bool last[3] = {true, true, true};
  static unsigned long at[3] = {0, 0, 0};
  for (int i = 0; i < 3; i++) {
    bool v = digitalRead(pins[i]);
    if (!v && last[i] && millis() - at[i] > 250) {
      at[i] = millis();
      aiSeenAt = millis();
      if (i == 0)      Serial.println("> AI Cam: " + applyFaceEvent("match", "Demo", "0.90"));
      else if (i == 1) Serial.println("> AI Cam: " + applyFaceEvent("unknown", "unknown", "0.14"));
      else             Serial.println("> AI Cam: " + applyFaceEvent("noface", "none", "0"));
    }
    last[i] = v;
  }
}
#endif

// ================= HTTP HANDLERS =================
void sendJson(bool ok, const String& msg) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", "{\"ok\":" + jsonBool(ok) + ",\"msg\":" + jsonStr(msg) + "}");
}

void handleRoot() {
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.send_P(200, "text/html", PAGE_HTML);
}

// Trạng thái quét hiện cho web: waiting | ok | fail | noface | timeout | idle
String scanShown() {
  if (scanState == "waiting") return millis() - scanAt < SCAN_TTL_MS ? "waiting" : "timeout";
  if (scanState == "idle") return "idle";
  return millis() - scanDoneAt < SCAN_SHOW_MS ? scanState : String("idle");
}

void handleStatus() {
  bool msgActive = screenMsg.length() && millis() - screenMsgAt < SCREEN_MSG_MS;
  String json;
  json.reserve(768);
  json = "{\"locked\":" + jsonBool(isLocked) +
         ",\"lockout\":" + String(lockoutRemainingSec()) +
         ",\"fails\":" + String(failCount) +
         ",\"maxFails\":" + String(MAX_FAILS) +
         ",\"weakPin\":" + jsonBool(usingDefaultPin) +
         ",\"hasPir\":" + jsonBool(USE_PIR) +
         ",\"motion\":" + jsonBool(motion) +
         ",\"alarm\":" + jsonBool(alarmOn) +
         ",\"msg\":" + jsonStr(msgActive ? screenMsg : String("")) +
         ",\"ai\":{\"on\":" + jsonBool(USE_FACE_AI) +
         ",\"online\":" + jsonBool(aiOnline()) +
         ",\"last\":" + jsonStr(faceLast) +
         ",\"ago\":" + String(faceLastAt ? (millis() - faceLastAt) / 1000 : 0) +
         ",\"scan\":" + jsonStr(scanShown()) +
         ",\"scanName\":" + jsonStr(scanName) +
         ",\"aiUrl\":" + jsonStr(aiIp ? "http://" + aiIp.toString() + ":" + String(AI_WEB_PORT) : String("")) +
         ",\"need2fa\":" + String(FACE_2FA && faceOkName.length() && millis() < faceOkUntil
                                      ? (faceOkUntil - millis()) / 1000 + 1 : 0) + "}" +
         ",\"cam\":{\"online\":" + jsonBool(camOnline()) +
         ",\"src\":" + jsonStr(CAM_URL) +
         ",\"key\":" + jsonStr(CAM_KEY) +
         ",\"ev\":[";
  for (int i = 0; i < snapCount; i++) {
    if (i) json += ",";
    json += "{\"i\":" + String(snaps[i].id) + ",\"t\":" + jsonStr(snaps[i].tag) +
            ",\"ago\":" + String((millis() - snaps[i].at) / 1000) + "}";
  }
  json += "]},\"log\":[";
  for (int i = 0; i < logCount; i++) {
    if (i) json += ",";
    json += jsonStr(logs[i]);
  }
  json += "]}";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

// ================= LÕI XỬ LÝ (dùng chung cho Web và Serial) =================
// Thử mở khóa bằng PIN. Trả về true nếu mở được; msg là thông báo cho người dùng.
bool tryUnlock(String pin, const String& source, String& msg) {
  unsigned long remain = lockoutRemainingSec();
  if (remain > 0) {
    msg = "Sai quá nhiều lần! Thử lại sau " + String(remain) + "s";
    return false;
  }
  pin.trim();
  if (!isValidPin(pin)) {
    msg = "PIN không hợp lệ (chỉ 4-8 chữ số)";
    return false;
  }
  if (checkPin(pin)) {
    resetFails();
    // Chế độ 2 lớp: PIN đúng nhưng chưa qua bước nhận diện khuôn mặt thì chưa mở
    if (USE_FACE_AI && FACE_2FA && !(faceOkName.length() && millis() < faceOkUntil)) {
      addLog("PIN đúng nhưng chưa nhận diện khuôn mặt");
      msg = "PIN đúng. Hãy nhìn vào camera để nhận diện khuôn mặt trước";
      return false;
    }
    unlockDoor(faceOkName.length() && millis() < faceOkUntil ? "PIN + khuôn mặt " + faceOkName : source);
    requestSnap("mo-pin");
    faceOkName = "";
    startFlash(FLASH_OK);
    msg = "Mở khóa thành công!";
    return true;
  }
  msg = registerFail("mở khóa");
  return false;
}

// Đổi PIN. PIN cũ sai cũng tính là 1 lần sai: không thể dùng đường đổi PIN để dò PIN.
bool tryChangePin(String oldPin, String newPin, String& msg) {
  unsigned long remain = lockoutRemainingSec();
  if (remain > 0) {
    msg = "Đang bị tạm khóa, thử lại sau " + String(remain) + "s";
    return false;
  }
  oldPin.trim();
  newPin.trim();
  if (!isValidPin(oldPin) || !checkPin(oldPin)) {
    msg = "PIN cũ không đúng. " + registerFail("đổi PIN");
    return false;
  }
  resetFails();
  if (!isValidPin(newPin)) { msg = "PIN mới phải gồm 4-8 chữ số"; return false; }
  if (isWeakPin(newPin))   { msg = "PIN mới quá dễ đoán (vd 0000, 1234, 4321)"; return false; }
  if (newPin == oldPin)    { msg = "PIN mới phải khác PIN cũ"; return false; }
  setPin(newPin);
  addLog("Đã đổi PIN");
  showMsg("Đã đổi PIN");
  msg = "Đổi PIN thành công!";
  return true;
}

void handleUnlock() {
  String msg;
  bool ok = tryUnlock(server.arg("pin"), "PIN trên web", msg);
  sendJson(ok, msg);
}

// ================= AI NHẬN DIỆN KHUÔN MẶT =================
// Tên người do máy chủ AI gửi: 1-24 ký tự, chỉ chữ không dấu, số, khoảng trắng, _ - .
bool isValidName(const String& n) {
  if (n.length() < 1 || n.length() > 24) return false;
  for (size_t i = 0; i < n.length(); i++) {
    char c = n[i];
    if (!(isAlphaNumeric(c) || c == ' ' || c == '_' || c == '-' || c == '.')) return false;
  }
  return true;
}

// HMAC-SHA256(FACE_SECRET, msg) dạng 64 ký tự hex thường
String hmacHex(const String& msg) {
  uint8_t mac[32];
  mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),
                  (const unsigned char*)FACE_SECRET, strlen(FACE_SECRET),
                  (const unsigned char*)msg.c_str(), msg.length(), mac);
  static const char* HEX_CHARS = "0123456789abcdef";
  String out;
  out.reserve(64);
  for (int i = 0; i < 32; i++) {
    out += HEX_CHARS[mac[i] >> 4];
    out += HEX_CHARS[mac[i] & 0x0F];
  }
  return out;
}

bool aiOnline() {
  return aiSeenAt != 0 && millis() - aiSeenAt < AI_OFFLINE_MS;
}

// Áp dụng kết quả nhận diện ĐÃ được xác thực (chữ ký HMAC đúng, hoặc lệnh giả lập trên Wokwi)
String applyFaceEvent(const String& event, const String& name, const String& score) {
  faceLastAt = millis();
  if (event == "noface") {      // PIR báo có người nhưng camera không thấy mặt: KHÔNG báo động
    scanState = "noface"; scanName = ""; scanDoneAt = millis();
    faceLast = "Không thấy mặt";
    addLog("Camera AI: không thấy khuôn mặt");
    showMsg("Không thấy khuôn mặt, hãy đứng gần camera");
    return "Không thấy mặt";
  }
  if (event == "match") {
    scanState = "ok"; scanName = name; scanDoneAt = millis();
    faceLast = name;
    unknownCount = 0;
    requestSnap("mat-" + name);
    if (FACE_2FA) {
      faceOkName = name;
      faceOkUntil = millis() + FACE_2FA_WINDOW_MS;
      addLog("Camera AI: nhận diện " + name + " (" + score + "), chờ PIN");
      showMsg("Xin chào " + name + "! Mời nhập PIN");
      return "Đã nhận diện, chờ PIN";
    }
    // Khuôn mặt đúng là xác thực thành công: xóa bộ đếm sai và tạm khóa
    resetFails();
    lockedOut = false;
    prefs.putBool("lkon", false);
    unlockDoor("khuôn mặt " + name + " " + score);
    showMsg("Xin chào " + name + "! Mời vào");
    startFlash(FLASH_OK);
    return "Đã mở khóa cho " + name;
  }

  // event == "unknown": có mặt nhưng không khớp ai đã nạp
  scanState = "fail"; scanName = ""; scanDoneAt = millis();
  faceLast = "Người lạ";
  if (unknownWindowStart == 0 || millis() - unknownWindowStart > FACE_UNKNOWN_WINDOW_MS) {
    unknownWindowStart = millis();
    unknownCount = 0;
  }
  unknownCount++;
  addLog("Camera AI: người lạ lần " + String(unknownCount));
  requestSnap("nguoi-la");
  showMsg("Người lạ trước cửa!");
  if (unknownCount >= FACE_UNKNOWN_ALARM && isLocked && !alarmOn) {
    startAlarm("Camera AI thấy người lạ " + String(FACE_UNKNOWN_ALARM) + " lần");
    unknownCount = 0;
    unknownWindowStart = 0;
  }
  return "Đã ghi nhận người lạ";
}

// GET /face/nonce : khóa cấp một số ngẫu nhiên dùng 1 lần cho máy chủ AI ký
void handleFaceNonce() {
  aiSeenAt = millis();
  uint8_t r[16];
  esp_fill_random(r, sizeof(r));
  static const char* HEX_CHARS = "0123456789abcdef";
  for (int i = 0; i < 16; i++) {
    faceNonce[2 * i]     = HEX_CHARS[r[i] >> 4];
    faceNonce[2 * i + 1] = HEX_CHARS[r[i] & 0x0F];
  }
  faceNonce[32] = '\0';
  faceNonceAt = millis();
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", "{\"nonce\":\"" + String(faceNonce) + "\"}");
}

// GET /face/ping : máy chủ AI báo "còn sống" mỗi vài giây
void handleFacePing() {
  aiSeenAt = millis();
  aiIp = server.client().remoteIP();
  // scan = số yêu cầu quét đang chờ (0 = không có). Máy AI chỉ xử lý ảnh khi scan > 0
  long id = (scanState == "waiting" && millis() - scanAt < SCAN_TTL_MS) ? scanId : 0;
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", "{\"ok\":true,\"msg\":\"pong\",\"scan\":" + String(id) + "}");
}

// POST /face/scan : nút "Quét mặt" trên web (cũng dùng khi chưa gắn PIR)
void handleScanReq() {
  if (!USE_FACE_AI) { sendJson(false, "Đã tắt nhận diện khuôn mặt"); return; }
  if (!isLocked) { sendJson(false, "Cửa đang mở"); return; }
  if (!aiOnline()) { sendJson(false, "Máy chủ AI chưa kết nối"); return; }
  if (lastScanReq && millis() - lastScanReq < SCAN_COOLDOWN_MS) { sendJson(false, "Vừa quét xong, chờ vài giây"); return; }
  requestScan();
  requestSnap("pir");
  sendJson(true, "Đang quét mặt...");
}

// POST /face : event=match|unknown|noface, name, score, sig
void handleFace() {
  aiSeenAt = millis();
  String event = server.arg("event");
  String name  = server.arg("name");
  String score = server.arg("score");
  String sig   = server.arg("sig");
  event.trim(); name.trim(); sig.trim(); sig.toLowerCase();

  // Nonce phải còn hạn, và bị xóa ngay sau 1 lần dùng (dù đúng hay sai)
  bool nonceOk = faceNonce[0] != '\0' && millis() - faceNonceAt < FACE_NONCE_TTL_MS;
  String nonce = faceNonce;
  faceNonce[0] = '\0';
  if (!nonceOk) {
    sendJson(false, "Nonce hết hạn, xin nonce mới");
    return;
  }
  if ((event != "match" && event != "unknown" && event != "noface") || !isValidName(name) || sig.length() != 64) {
    addLog("Camera AI: dữ liệu không hợp lệ");
    sendJson(false, "Dữ liệu không hợp lệ");
    return;
  }
  String expect = hmacHex(nonce + "|" + event + "|" + name);
  if (!safeEquals((const uint8_t*)expect.c_str(), (const uint8_t*)sig.c_str(), 64)) {
    addLog("Camera AI: chữ ký sai, bỏ qua");
    sendJson(false, "Chữ ký sai");
    return;
  }

  sendJson(true, applyFaceEvent(event, name, score));
}

// GET /cam/poll?key=... : ESP32-CAM hỏi mỗi 0.5 giây. Trả về text cho camera dễ đọc:
//   seq <số sự kiện mới nhất>
//   <id> <tag>        (mỗi dòng 1 lệnh chụp còn mới, cũ nhất trước)
void handleCamPoll() {
  if (server.arg("key") != CAM_KEY) {
    server.send(403, "text/plain", "Sai key");
    return;
  }
  if (!camOnline()) addLog("Camera ESP32-CAM đã kết nối");
  camSeenAt = millis();
  String out = "seq " + String(snapSeq) + "\n";
  for (int i = snapCount - 1; i >= 0; i--) {
    if (millis() - snaps[i].at < SNAP_FRESH_MS) out += String(snaps[i].id) + " " + snaps[i].tag + "\n";
  }
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/plain", out);
}

// Khóa từ web KHÔNG tắt được báo động: chỉ PIN đúng hoặc nút trong nhà mới tắt được
void handleLock() {
  lockDoor("web");
  sendJson(true, "Đã khóa cửa");
}

void handleChangePin() {
  String msg;
  bool ok = tryChangePin(server.arg("old"), server.arg("new"), msg);
  sendJson(ok, msg);
}

void handleNotFound() {
  server.send(404, "text/plain", "Not found");
}

// ================= LỆNH QUA SERIAL MONITOR (115200 baud) =================
// Dùng khi không mở được web, ví dụ trên Wokwi. Gõ "help" để xem lệnh.
String serialLine;

void printStatus() {
  Serial.printf("Cửa: %s | tạm khóa: %lus | sai: %d/%d | báo động: %s | PIR: %s | camera AI: %s\n",
                isLocked ? "KHÓA" : "MỞ", lockoutRemainingSec(), failCount, MAX_FAILS,
                alarmOn ? "BẬT" : "tắt", motion ? "có người" : "không",
                faceLast.length() ? faceLast.c_str() : "--");
}

void runCommand(String line) {
  line.trim();
  if (!line.length()) return;
  Serial.println("$ " + line);
  int sp = line.indexOf(' ');
  String cmd = sp < 0 ? line : line.substring(0, sp);
  String arg = sp < 0 ? "" : line.substring(sp + 1);
  cmd.toLowerCase();
  arg.trim();
  String msg;
  if (cmd == "pin") {
    tryUnlock(arg, "PIN qua Serial", msg);
    Serial.println("> " + msg);
  } else if (cmd == "lock") {
    lockDoor("Serial");
    Serial.println("> Đã khóa cửa (báo động nếu có vẫn tiếp tục)");
  } else if (cmd == "doipin") {
    int s2 = arg.indexOf(' ');
    tryChangePin(s2 < 0 ? arg : arg.substring(0, s2), s2 < 0 ? "" : arg.substring(s2 + 1), msg);
    Serial.println("> " + msg);
  } else if (cmd == "status") {
    printStatus();
#ifdef WOKWI_SIM
  } else if (cmd == "face") {
    // Chỉ có ở bản Wokwi: giả lập kết quả của máy chủ AI (Wokwi không có camera)
    aiSeenAt = millis();
    if (arg == "?" || arg == "unknown") Serial.println("> " + applyFaceEvent("unknown", "unknown", "0.14"));
    else if (arg == "none")           Serial.println("> " + applyFaceEvent("noface", "none", "0"));
    else if (isValidName(arg))        Serial.println("> " + applyFaceEvent("match", arg, "0.90"));
    else                              Serial.println("> Dùng: face <Tên không dấu> | face ? (mặt lạ -> báo động) | face none (không thấy mặt)");
  } else if (cmd == "scan") {
    // Giả lập nút "Quét mặt" trên web / PIR: khóa gửi yêu cầu cho AI Cam
    Serial.println(requestScan() ? "> AI Cam: đã yêu cầu quét mặt, chờ kết quả (face ... / nút AI)" : "> Chưa quét lại được (chờ hết cooldown)");
#endif
  } else {
    Serial.println("Lệnh: pin <PIN> | lock | doipin <PIN cũ> <PIN mới> | status"
#ifdef WOKWI_SIM
                   " | scan | face <Tên> | face ? | face none"
#endif
                   );
  }
}

void handleSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (serialLine.length()) runCommand(serialLine);
      serialLine = "";
    } else if (serialLine.length() < 64) {
      serialLine += c;
    }
  }
}

// ================= SETUP / LOOP =================
void setup() {
  Serial.begin(115200);

  for (int pin : GND_PINS) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
  }

  pinMode(PIN_RELAY_LOCK, OUTPUT);
  pinMode(PIN_RELAY_ALARM, OUTPUT);
  setRelay(PIN_RELAY_LOCK, false);
  setRelay(PIN_RELAY_ALARM, false);
  pinMode(PIN_LED_GREEN, OUTPUT);
  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  pinMode(PIN_BTN_EXIT, INPUT_PULLUP);
  pinMode(PIN_BTN_LOCK, INPUT_PULLUP);
  pinMode(PIN_PIR, INPUT);
#ifdef WOKWI_SIM
  pinMode(PIN_SIM_AI_MATCH, INPUT_PULLUP);
  pinMode(PIN_SIM_AI_UNKNOWN, INPUT_PULLUP);
  pinMode(PIN_SIM_AI_NOFACE, INPUT_PULLUP);
#endif

  prefs.begin("smartlock", false);
  loadPin();

  // Khôi phục bộ đếm sai; nếu đang tạm khóa lúc mất điện thì tạm khóa lại từ đầu
  failCount = prefs.getUChar("fails", 0);
  lockLevel = prefs.getUChar("lklv", 0);
  if (prefs.getBool("lkon", false)) {
    beginLockout();
    addLog("Khởi động lại khi đang tạm khóa: tạm khóa lại " + String(lockoutDuration / 1000) + "s");
  }

  lockDoor("khởi động");
  if (usingDefaultPin) addLog("Cảnh báo: đang dùng PIN mặc định");

#ifdef WOKWI_SIM
  // Wokwi chỉ có mạng Wokwi-GUEST (không mật khẩu, kênh 6). Web mở được qua Wokwi Private
  // Gateway (bản trả phí) tại http://localhost:9080 ; bản miễn phí thì thử bằng lệnh Serial.
  WiFi.begin("Wokwi-GUEST", "", 6);
  Serial.println("Wokwi: dang ket noi Wokwi-GUEST. Go \"help\" trong Serial Monitor de thu bang lenh.");
#else
  // Kênh 1, không ẩn SSID, tối đa 8 thiết bị: điện thoại, tablet /screen, ESP32-CAM, máy chủ AI...
  WiFi.softAP(AP_SSID, AP_PASS, 1, 0, 8);
  WiFi.setTxPower(WIFI_POWER_11dBm);   // giảm công suất phát để bớt sụt nguồn (brownout) khi cấp điện qua USB
  Serial.print("WiFi: ");
  Serial.println(AP_SSID);
  Serial.print("Ban phim:   http://");
  Serial.println(WiFi.softAPIP());
  Serial.print("Man hinh:   http://");
  Serial.print(WiFi.softAPIP());
  Serial.println("/screen");
  Serial.println("Go \"help\" trong Serial Monitor de xem lenh.");
#endif

  server.on("/", HTTP_GET, handleRoot);
  server.on("/screen", HTTP_GET, handleRoot);
  server.on("/status", HTTP_GET, handleStatus);
  server.on("/unlock", HTTP_POST, handleUnlock);
  server.on("/lock", HTTP_POST, handleLock);
  server.on("/changepin", HTTP_POST, handleChangePin);
  server.on("/cam/poll", HTTP_GET, handleCamPoll);
  if (USE_FACE_AI) {
    server.on("/face/nonce", HTTP_GET, handleFaceNonce);
    server.on("/face/ping", HTTP_GET, handleFacePing);
    server.on("/face/scan", HTTP_POST, handleScanReq);
    server.on("/face", HTTP_POST, handleFace);
  }
  server.onNotFound(handleNotFound);
  server.begin();
}

void loop() {
  server.handleClient();
  handleSerial();
  handleButtons();
  readSensors();
#ifdef WOKWI_SIM
  handleSimAiButtons();
#endif

  if (DEBUG_PIR) {
    static unsigned long lastDebug = 0;
    if (millis() - lastDebug >= 500) {
      lastDebug = millis();
      Serial.printf("PIR=%d | motion=%d | locked=%d | alarm=%d\n",
                    digitalRead(PIN_PIR), motion, isLocked, alarmOn);
    }
  }

  // Tự khóa lại khi hết thời gian mở khóa
  if (!isLocked && millis() - unlockedAt >= AUTO_LOCK_MS) {
    lockDoor("tự động");
  }

  if (alarmOn && millis() - alarmStart >= ALARM_MS) stopAlarm();

  updateLeds();
}

// ================= GIAO DIỆN WEB =================
// Một trang dùng cho 2 chế độ: "/" = màn hình + bàn phím, "/screen" = chỉ màn hình
extern const char PAGE_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="vi">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<title>Smart Lock</title>
<style>
:root{--bg:#0b1120;--bg2:#0f172a;--card:#141c2e;--card2:#182238;--line:#24304c;--line2:#33415c;--txt:#e7edf6;--muted:#8b99ae;--faint:#5f6f88;--accent:#4c8dff;--ok:#34d399;--bad:#f87171;--warn:#f0b429}
[data-theme="light"]{--bg:#eef2f7;--bg2:#e3eaf3;--card:#ffffff;--card2:#f7f9fc;--line:#dce4ef;--line2:#c6d1e0;--txt:#17243a;--muted:#5b6a80;--faint:#8292a7;--accent:#2f6bff;--ok:#0e9f6e;--bad:#dc2626;--warn:#b45309}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;padding:0}
html{background:var(--bg)}
body{font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,"Helvetica Neue",Arial,sans-serif;background:radial-gradient(880px 600px at 50% -12%,var(--bg2) 0%,var(--bg) 58%) fixed;color:var(--txt);min-height:100dvh;padding:calc(14px + env(safe-area-inset-top)) 16px calc(22px + env(safe-area-inset-bottom));-webkit-font-smoothing:antialiased;font-size:15px;line-height:1.45}
.wrap{max-width:400px;margin:0 auto}
header{display:flex;align-items:center;justify-content:space-between;gap:10px;margin-bottom:16px}
.brand{display:flex;align-items:center;gap:10px;min-width:0}
.mark{width:40px;height:40px;border-radius:12px;background:linear-gradient(135deg,#3b82f6,#1e3a8a);display:flex;align-items:center;justify-content:center;color:#fff;flex:none;box-shadow:0 4px 14px -6px rgba(59,130,246,.5)}
.mark svg{width:21px;height:21px}
.brand h1{font-size:16px;font-weight:600;margin:0;letter-spacing:.1px}
.brand p{font-size:12px;color:var(--muted);margin:2px 0 0}
.head-act{display:flex;align-items:center;gap:8px;flex:none}
.live{display:flex;align-items:center;gap:7px;font-size:12px;color:var(--muted);background:var(--card);border:1px solid var(--line);border-radius:999px;padding:7px 12px}
.live i{width:7px;height:7px;border-radius:50%;background:var(--ok)}
.live.off i{background:var(--bad)}
.icon-btn{width:40px;height:40px;border:1px solid var(--line);border-radius:12px;background:var(--card);color:var(--muted);display:flex;align-items:center;justify-content:center;cursor:pointer;flex:none;transition:color .15s,border-color .15s}
.icon-btn:hover{color:var(--txt);border-color:var(--line2)}
.icon-btn svg{width:19px;height:19px}
.card{background:linear-gradient(180deg,var(--card),var(--card2));border:1px solid var(--line);border-radius:16px;padding:18px 18px 16px}
.status{text-align:center}
.label{font-size:11px;font-weight:600;letter-spacing:1.7px;color:var(--faint);text-transform:uppercase}
#big{font-size:40px;font-weight:700;letter-spacing:.5px;margin:14px 0 3px;font-variant-numeric:tabular-nums}
#smsg{min-height:21px;font-size:14px;color:var(--muted);margin:0 0 13px}
.c-bad{color:var(--bad)}.c-ok{color:var(--ok)}.c-warn{color:var(--warn)}
.blink{animation:bl .5s steps(1) infinite}
@keyframes bl{50%{opacity:.3}}
.chips{display:flex;gap:8px;justify-content:center}
.chip{flex:1;min-width:0;background:var(--card);border:1px solid var(--line);border-radius:10px;padding:9px 6px;font-size:12px;color:var(--muted);display:flex;align-items:center;justify-content:center;gap:6px}
.chip .dot{width:7px;height:7px;border-radius:50%;flex:none}
.dot.ok{background:var(--ok)}.dot.bad{background:var(--bad)}.dot.warn{background:var(--warn)}.dot.off{background:var(--faint)}
#sAi{display:none;margin-top:8px}
#sAi.ok{color:var(--ok)}#sAi.bad{color:var(--bad)}
#warn{display:none;margin-top:12px;padding:11px 13px;border-radius:12px;font-size:13px;color:var(--warn);background:color-mix(in srgb,var(--warn) 9%,transparent);border:1px solid color-mix(in srgb,var(--warn) 32%,transparent)}
.panel{margin-top:14px}
#dots{font-size:26px;letter-spacing:6px;text-align:center;height:38px;line-height:38px;color:var(--muted)}
#dots span.on{color:var(--accent)}
#tries{text-align:center;font-size:12px;color:var(--warn);min-height:16px;margin-bottom:6px}
.pad{display:grid;grid-template-columns:repeat(3,1fr);gap:11px}
.pad button{height:60px;font-size:22px;font-weight:500;border:1px solid var(--line2);border-radius:14px;background:linear-gradient(180deg,var(--card2),var(--card));color:var(--txt);cursor:pointer;touch-action:manipulation;transition:transform .06s,background .15s}
.pad button:active{transform:scale(.95);background:var(--line)}
.pad .ok{border-color:color-mix(in srgb,var(--ok) 35%,transparent);background:color-mix(in srgb,var(--ok) 13%,transparent);color:var(--ok)}
.pad .clr{border-color:color-mix(in srgb,var(--bad) 32%,transparent);background:color-mix(in srgb,var(--bad) 11%,transparent);color:var(--bad)}
#msg{min-height:22px;margin:13px 0 2px;text-align:center;font-size:14px}
.ok-msg{color:var(--ok)}.err-msg{color:var(--bad)}
.btn{width:100%;min-height:46px;padding:12px;border:1px solid color-mix(in srgb,var(--accent) 42%,transparent);border-radius:12px;background:color-mix(in srgb,var(--accent) 13%,transparent);color:var(--accent);font-size:15px;font-weight:600;cursor:pointer;margin-top:10px;touch-action:manipulation}
.btn:active{opacity:.8}
details{background:var(--card);border:1px solid var(--line);border-radius:14px;margin-top:12px;overflow:hidden}
summary{min-height:46px;padding:14px 16px;font-size:14px;font-weight:500;cursor:pointer;list-style:none;display:flex;align-items:center;justify-content:space-between}
summary::-webkit-details-marker{display:none}
summary::after{content:"+";color:var(--muted);font-size:16px;font-weight:400}
details[open] summary::after{content:"–"}
.dbody{padding:0 16px 16px}
input{padding:12px;margin:5px 0;border-radius:11px;border:1px solid var(--line2);width:100%;font-size:16px;background:var(--bg);color:var(--txt);outline:none}
input:focus{border-color:var(--accent)}
.hint{font-size:12px;color:var(--muted);margin:4px 0 0}
#log{list-style:none;padding:0;margin:4px 0 0;font-size:13px;color:var(--muted)}
#log li{padding:8px 0;border-bottom:1px solid var(--line);overflow-wrap:anywhere}
#log li:last-child{border-bottom:none}
.cam{margin-top:12px;padding:14px}
.camhead{display:flex;align-items:center;justify-content:space-between;gap:8px;margin-bottom:10px}
.view{position:relative;aspect-ratio:4/3;border-radius:12px;overflow:hidden;background:var(--bg);border:1px solid var(--line)}
.view img{display:block;width:100%;height:100%;object-fit:cover}
#camOff{position:absolute;inset:0;display:none;align-items:center;justify-content:center;padding:12px;text-align:center;font-size:14px;color:var(--muted)}
.view.off #camOff{display:flex}.view.off img{visibility:hidden}
.tbtn{min-height:44px;padding:0 14px;border:1px solid var(--line2);border-radius:10px;background:var(--card);color:var(--muted);font-size:13px;cursor:pointer;flex:none;touch-action:manipulation}
.tbtn.on{color:var(--warn);border-color:color-mix(in srgb,var(--warn) 40%,transparent)}
.tbtn svg{width:15px;height:15px;vertical-align:-2px;margin-right:5px}
.camfoot{display:flex;justify-content:flex-end;margin-top:10px}
.scanrow{display:flex;gap:8px;margin-top:10px;flex-wrap:wrap}
.scanrow a.tbtn{display:inline-flex;align-items:center;text-decoration:none;line-height:1;min-height:44px;padding:0 14px}
#scanTxt{display:none;margin-top:8px}
body.screen-only .scanrow{display:none}
#evl{display:none;margin-top:14px}
.evs{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:8px;margin-top:8px}
.evs a{display:block;min-width:0;color:var(--muted);text-decoration:none;font-size:11px}
.evs img{display:block;width:100%;aspect-ratio:4/3;object-fit:cover;border-radius:8px;background:var(--bg);border:1px solid var(--line)}
.evs span{display:block;margin-top:4px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.evs .hot span{color:var(--bad)}
body.screen-only .cam{padding:14px}
body.screen-only .view{width:min(100%,64vh);margin:0 auto}
body.screen-only .camfoot,body.screen-only #evl{display:none!important}
body.screen-only{padding:0;display:flex;align-items:center;justify-content:center;min-height:100dvh}
body.screen-only header{display:none}
body.screen-only .wrap{width:100%;max-width:92vw}
body.screen-only .ctrl,body.screen-only #warn{display:none!important}
body.screen-only .status{padding:26px 20px}
body.screen-only #big{font-size:min(16vw,96px)}
body.screen-only #smsg{font-size:min(4.5vw,28px);min-height:6vw}
body.screen-only .chip{font-size:3.6vw}
</style>
</head>
<body>
<div class="wrap">
<header>
<div class="brand"><div class="mark"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="3" y="11" width="18" height="11" rx="2"/><path d="M7 11V7a5 5 0 0 1 10 0v4"/></svg></div><div><h1>Smart Lock</h1><p>ESP32 · điều khiển cửa</p></div></div>
<div class="head-act">
<div class="live" id="live"><i></i><span id="liveTxt">Trực tuyến</span></div>
<button class="icon-btn" id="themeBtn" aria-label="Đổi sáng tối"><svg id="iconSun" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="4"/><path d="M12 2v2M12 20v2M4.93 4.93l1.41 1.41M17.66 17.66l1.41 1.41M2 12h2M20 12h2M6.34 17.66l-1.41 1.41M19.07 4.93l-1.41 1.41"/></svg><svg id="iconMoon" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z"/></svg></button>
</div>
</header>
<div class="card status">
<div class="label">Trạng thái cửa</div>
<div id="big">...</div>
<div id="smsg"></div>
<div class="chips"><div class="chip" id="sMotion"><span class="dot off"></span><span></span></div><div class="chip" id="sAlarm"><span class="dot off"></span><span></span></div></div>
<div class="chip" id="sAi">--</div>
<div class="scanrow"><button class="tbtn" id="scanBtn" onclick="scanNow()"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M4 7V5a2 2 0 0 1 2-2h2M16 3h2a2 2 0 0 1 2 2v2M20 17v2a2 2 0 0 1-2 2h-2M8 21H6a2 2 0 0 1-2-2v-2"/></svg>Quét mặt</button><a class="tbtn" id="enrollLink" target="_blank" rel="noopener"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M12 5v14M5 12h14"/></svg>Thêm khuôn mặt</a></div>
<div class="chip" id="scanTxt"></div>
</div>
<div class="card cam">
<div class="camhead"><div class="label">Camera trước cửa</div><div class="live off" id="camLive"><i></i><span id="camTxt">Đang chờ</span></div></div>
<div class="view off" id="view"><img id="camImg" alt="Camera trước cửa"><div id="camOff">Chưa thấy ESP32-CAM (192.168.4.50)</div></div>
<div class="camfoot"><button class="tbtn" id="flashBtn" onclick="flash()"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polygon points="13 2 3 14 12 14 11 22 21 10 12 10 13 2"/></svg>Đèn</button></div>
<div id="evl"><div class="label">Ảnh sự kiện</div><div class="evs" id="evs"></div></div>
</div>
<div id="warn">Khóa đang dùng PIN mặc định. Hãy đổi PIN ở mục "Đổi mã PIN" bên dưới.</div>
<div class="ctrl">
<div class="panel">
<div id="dots">----</div>
<div id="tries"></div>
<div class="pad">
<button onclick="press(1)">1</button><button onclick="press(2)">2</button><button onclick="press(3)">3</button>
<button onclick="press(4)">4</button><button onclick="press(5)">5</button><button onclick="press(6)">6</button>
<button onclick="press(7)">7</button><button onclick="press(8)">8</button><button onclick="press(9)">9</button>
<button class="clr" onclick="clr()">C</button><button onclick="press(0)">0</button><button class="ok" onclick="send()">OK</button>
</div>
<div id="msg"></div>
<button class="btn" onclick="lockNow()">Khóa ngay</button>
</div>
<details>
<summary>Đổi mã PIN</summary>
<div class="dbody">
<input id="oldPin" type="password" inputmode="numeric" autocomplete="off" placeholder="PIN cũ">
<input id="newPin" type="password" inputmode="numeric" autocomplete="off" placeholder="PIN mới (4-8 số)">
<p class="hint">Không dùng PIN dễ đoán như 0000, 1111, 1234, 4321.</p>
<button class="btn" onclick="changePin()">Lưu</button>
</div>
</details>
<details open>
<summary>Nhật ký</summary>
<div class="dbody"><ul id="log"></ul></div>
</details>
</div>
</div>
<script>
if(location.pathname === '/screen') document.body.classList.add('screen-only');
let pin = '';
function $(id){ return document.getElementById(id); }
function show(){
  const d = $('dots'); d.textContent = '';
  if(!pin.length){ d.textContent = '----'; return; }
  for(let i=0;i<pin.length;i++){ const s=document.createElement('span'); s.className='on'; s.textContent='●'; d.appendChild(s); }
}
function press(k){ if(pin.length < 8){ pin += k; show(); } }
function clr(){ pin = ''; show(); }
function msg(t, ok){ $('msg').textContent = t; $('msg').className = ok ? 'ok-msg' : 'err-msg'; }
function online(on){ $('live').className = on ? 'live' : 'live off'; $('liveTxt').textContent = on ? 'Trực tuyến' : 'Mất kết nối'; }
function mmss(s){ return s >= 60 ? Math.floor(s/60) + ':' + String(s%60).padStart(2,'0') : s + 's'; }

async function post(url, data){
  try{
    const r = await fetch(url, {method:'POST',
      headers:{'Content-Type':'application/x-www-form-urlencoded'},
      body:new URLSearchParams(data)});
    return await r.json();
  }catch(e){ return {ok:false, msg:'Mất kết nối với khóa'}; }
}
async function send(){
  if(pin.length < 4){ msg('PIN phải có 4-8 chữ số', false); return; }
  const j = await post('/unlock', {pin});
  msg(j.msg, j.ok); clr(); refresh();
}
async function scanNow(){ const j = await post('/face/scan', {}); msg(j.msg, j.ok); refresh(); }
async function lockNow(){ const j = await post('/lock', {}); msg(j.msg, j.ok); refresh(); }
async function changePin(){
  const o = $('oldPin'), n = $('newPin');
  if(!/^[0-9]{4,8}$/.test(n.value.trim())){ msg('PIN mới phải gồm 4-8 chữ số', false); return; }
  const j = await post('/changepin', {old:o.value, new:n.value});
  msg(j.msg, j.ok); o.value = ''; n.value = ''; refresh();
}
let cam = null, camLoop = false, flashOn = false, evKey = '';
const EV = {'pir':'Có người','bao-dong':'Báo động','nguoi-la':'Người lạ','sai-pin':'Sai PIN','mo-pin':'Mở bằng PIN'};
function camUrl(path, q){ return cam.src + path + '?key=' + encodeURIComponent(cam.key) + (q || ''); }
function camNext(){
  if(!cam || document.hidden){ setTimeout(camNext, 1000); return; }
  $('camImg').src = camUrl('/capture', '&t=' + Date.now());
}
$('camImg').onload = () => { $('view').classList.remove('off'); setTimeout(camNext, 300); };
$('camImg').onerror = () => { $('view').classList.add('off'); setTimeout(camNext, 3000); };
async function flash(){
  if(!cam) return;
  flashOn = !flashOn;
  $('flashBtn').classList.toggle('on', flashOn);
  try{ await fetch(camUrl('/flash', '&on=' + (flashOn ? 1 : 0)), {mode:'no-cors'}); }catch(e){}
}
function evName(t){ return t.startsWith('mat-') ? t.slice(4) : (EV[t] || t); }
function ago(s){ return s < 60 ? s + 's' : s < 3600 ? Math.floor(s/60) + ' phút' : Math.floor(s/3600) + ' giờ'; }
function renderCam(c){
  cam = c;
  $('camLive').className = c.online ? 'live' : 'live off';
  $('camTxt').textContent = c.online ? 'Trực tuyến' : 'Mất kết nối';
  if(!camLoop){ camLoop = true; camNext(); }
  const box = $('evs'), k = c.ev.map(e => e.i).join(',');
  $('evl').style.display = c.ev.length ? 'block' : 'none';
  if(k !== evKey){
    evKey = k; box.textContent = '';
    c.ev.forEach(e => {
      const a = document.createElement('a'), im = document.createElement('img'), sp = document.createElement('span');
      a.href = camUrl('/event', '&i=' + e.i); a.target = '_blank'; a.rel = 'noopener';
      if(e.t === 'nguoi-la' || e.t === 'bao-dong' || e.t === 'sai-pin') a.className = 'hot';
      im.alt = evName(e.t); im.dataset.n = 0;
      im.onerror = () => { const n = +im.dataset.n + 1; im.dataset.n = n; if(n < 5) setTimeout(() => { im.src = a.href + '&r=' + n; }, 1500); };
      im.src = a.href;
      a.append(im, sp); box.appendChild(a);
    });
  }
  [...box.children].forEach((a, n) => { a.lastChild.textContent = evName(c.ev[n].t) + ' · ' + ago(c.ev[n].ago); });
}
function big(text, cls){ $('big').textContent = text; $('big').className = cls; }
async function refresh(){
  try{
    const j = await (await fetch('/status', {cache:'no-store'})).json();
    online(true);
    if(j.alarm) big('ALARM', 'c-bad blink');
    else if(j.lockout > 0) big('WAIT ' + mmss(j.lockout), 'c-warn');
    else if(j.locked) big('LOCKED', 'c-bad');
    else big('OPEN', 'c-ok');
    $('smsg').textContent = j.msg || (j.motion && j.locked ? 'Mời nhập mã PIN...' : '');
    const m = $('sMotion'), mo = m.querySelector('span:last-child');
    if(!j.hasPir){ m.querySelector('.dot').className = 'dot off'; mo.textContent = 'Cảm biến tắt'; }
    else if(!j.locked){ m.querySelector('.dot').className = 'dot ok'; mo.textContent = 'Đã mở'; }
    else { m.querySelector('.dot').className = j.motion ? 'dot warn' : 'dot off'; mo.textContent = j.motion ? 'Có người' : 'Không có ai'; }
    const a = $('sAlarm'), ao = a.querySelector('span:last-child');
    a.querySelector('.dot').className = j.alarm ? 'dot bad' : 'dot off';
    ao.textContent = j.alarm ? 'Báo động' : 'Bình thường';
    $('tries').textContent = j.fails > 0 && j.lockout == 0 ? 'Còn ' + (j.maxFails - j.fails) + ' lần thử' : '';
    $('warn').style.display = j.weakPin ? 'block' : 'none';
    const ai = j.ai, sAi = $('sAi');
    if(ai && ai.on){
      sAi.style.display = 'flex';
      let t = ai.online ? 'Camera AI trực tuyến' : 'Camera AI mất kết nối';
      if(ai.last) t += ' · ' + ai.last + ' (' + ai.ago + 's)';
      if(ai.need2fa) t = 'Đã nhận diện ' + ai.last + ' · nhập PIN (' + ai.need2fa + 's)';
      sAi.textContent = t;
      sAi.className = 'chip ' + (ai.online ? 'ok' : 'bad');
      const M = {waiting:'Đang quét mặt...', ok:'Xin chào ' + (ai.scanName || ''), fail:'Không đúng khuôn mặt', noface:'Không thấy khuôn mặt, đứng gần hơn', timeout:'Máy chủ AI chưa trả lời'};
      const tx = $('scanTxt');
      if(M[ai.scan]){ tx.style.display = 'flex'; tx.textContent = M[ai.scan]; tx.className = 'chip ' + (ai.scan === 'ok' ? 'ok' : ai.scan === 'waiting' ? '' : 'bad'); }
      else tx.style.display = 'none';
      const el = $('enrollLink');
      if(ai.aiUrl && ai.online){ el.href = ai.aiUrl + '/enroll'; el.onclick = null; }
      else { el.href = '#'; el.onclick = () => { alert('Máy chủ AI chưa kết nối.\nNối laptop vào WiFi SmartLock-ESP32 rồi chạy face_ai.py serve'); return false; }; }
    } else sAi.style.display = 'none';
    if(j.cam) renderCam(j.cam);
    const ul = $('log'); ul.textContent = '';
    j.log.forEach(l => { const li = document.createElement('li'); li.textContent = l; ul.appendChild(li); });
  }catch(e){
    online(false);
    big('MẤT KẾT NỐI', 'c-warn');
  }
}
// Đổi sáng / tối
try{ if(localStorage.getItem('sl-theme') === 'light') document.documentElement.dataset.theme = 'light'; }catch(e){}
const sun = $('iconSun'), moon = $('iconMoon');
function renderTheme(){ const light = document.documentElement.dataset.theme === 'light'; sun.style.display = light ? 'none' : ''; moon.style.display = light ? '' : 'none'; }
$('themeBtn').onclick = () => { document.documentElement.dataset.theme = document.documentElement.dataset.theme === 'light' ? 'dark' : 'light'; try{ localStorage.setItem('sl-theme', document.documentElement.dataset.theme); }catch(e){} renderTheme(); };
renderTheme();
show(); refresh(); setInterval(refresh, 1000);
</script>
</body>
</html>
)rawliteral";
