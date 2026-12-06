/*
 * CAMERA CHO KHÓA CỬA THÔNG MINH - ESP32-CAM (AI-Thinker, cảm biến OV2640)
 *
 * Camera là "mắt" của khóa, có 3 việc:
 *   1. Cho máy chủ AI lấy ảnh JPEG để nhận diện khuôn mặt (người quen -> mở cửa, người lạ -> báo động)
 *   2. Hình trực tiếp trước cửa trên trang điều khiển của khóa (http://192.168.4.1)
 *   3. Chụp ẢNH SỰ KIỆN: cứ 0.5 giây hỏi khóa GET /cam/poll; khóa có sự kiện
 *      (người lạ, sai PIN, báo động, có người trước cửa, mở cửa) thì camera chụp và giữ
 *      8 ảnh gần nhất trong PSRAM để xem lại trên trang khóa.
 * Vào WiFi do khóa phát (SmartLock-ESP32) với IP cố định 192.168.4.50.
 *
 *   GET /             trang xem camera (tự làm mới ảnh)            cần ?key=CAM_KEY
 *   GET /capture      1 ảnh JPEG 640x480                          cần ?key=CAM_KEY
 *   GET /flash?on=1   bật/tắt đèn flash GPIO4 (khi trời tối)        cần ?key=CAM_KEY
 *   GET /event?i=N    ảnh sự kiện số N (do khóa đánh số)            cần ?key=CAM_KEY
 *   GET /status       JSON: uptime, RSSI, số ảnh đã chụp (không cần key)
 *
 * Việc nhận diện chạy ở máy chủ AI (ai_server/face_ai.py), không chạy trên ESP32-CAM:
 * mô hình SFace cần ~37MB, lớn hơn nhiều so với 4MB PSRAM của ESP32-CAM.
 *
 * Arduino IDE: board "AI Thinker ESP32-CAM", PSRAM Enabled.
 * Nạp code qua đế ESP32-CAM-MB (cổng micro USB) hoặc mạch USB-TTL (nối IO0 xuống GND khi nạp).
 * Cắm dây khi chạy: chỉ cần nguồn 5V + GND (đế MB cắm USB, hoặc chân 5V/GND vào thanh nguồn
 * breadboard). KHÔNG có dây tín hiệu nối sang ESP32 khóa: hai mạch nói chuyện qua WiFi.
 * Sơ đồ: docs/esp32cam_noi_day.png, docs/esp32cam_nap_code.png
 */

#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include "esp_camera.h"

// ===== WiFi của khóa =====
const char* WIFI_SSID = "SmartLock-ESP32";
const char* WIFI_PASS = "12345678";
const IPAddress CAM_IP(192, 168, 4, 50);   // IP cố định để máy chủ AI biết chỗ lấy ảnh
const IPAddress GATEWAY(192, 168, 4, 1);   // chính là con khóa ESP32
const IPAddress SUBNET(255, 255, 255, 0);
const char* LOCK_POLL_URL = "http://192.168.4.1/cam/poll?key=";

// Khóa truy cập ảnh: máy chủ AI gửi kèm ?key=... (đặt giống CAM_KEY trong ai_server/config.json)
const char* CAM_KEY = "nhom08-cam-key";

// ===== Chân camera AI-Thinker =====
#define PWDN_GPIO_NUM  32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM  0
#define SIOD_GPIO_NUM  26
#define SIOC_GPIO_NUM  27
#define Y9_GPIO_NUM    35
#define Y8_GPIO_NUM    34
#define Y7_GPIO_NUM    39
#define Y6_GPIO_NUM    36
#define Y5_GPIO_NUM    21
#define Y4_GPIO_NUM    19
#define Y3_GPIO_NUM    18
#define Y2_GPIO_NUM    5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM  23
#define PCLK_GPIO_NUM  22
#define FLASH_LED_PIN  4

WebServer server(80);
unsigned long frames = 0;
unsigned long lastWifiTry = 0;
bool cameraOk = false;

// ===== Ảnh sự kiện: 8 ảnh gần nhất trong PSRAM =====
const int EV_MAX = 8;
const unsigned long POLL_MS = 500;
struct CamEvent { long id; uint8_t* buf; size_t len; };
CamEvent events[EV_MAX];
SemaphoreHandle_t evMutex;          // bảo vệ events[] vì poll chạy ở task riêng
volatile unsigned long lastPollOk = 0;   // lần cuối hỏi khóa thành công
long lockSeq = -1;                 // số sự kiện cuối đã xử lý (-1 = chưa đồng bộ với khóa)
unsigned long lastPoll = 0;

extern const char VIEW_HTML[] PROGMEM;

bool keyOk() {
  if (server.arg("key") == CAM_KEY) return true;
  server.send(403, "text/plain", "Sai key");
  return false;
}

void handleView() {
  if (!keyOk()) return;
  server.send_P(200, "text/html", VIEW_HTML);
}

void handleCapture() {
  if (!keyOk()) return;
  if (!cameraOk) { server.send(503, "text/plain", "Camera loi"); return; }
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) { server.send(503, "text/plain", "Khong chup duoc anh"); return; }
  frames++;
  server.sendHeader("Cache-Control", "no-store");
  server.setContentLength(fb->len);
  server.send(200, "image/jpeg", "");
  server.sendContent((const char*)fb->buf, fb->len);
  esp_camera_fb_return(fb);
}

// Chụp 1 ảnh cho sự kiện số id của khóa, chép sang PSRAM (bộ đệm camera phải trả lại ngay)
void snapEvent(long id, const String& tag) {
  if (!cameraOk || !psramFound()) return;
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) return;
  uint8_t* copy = (uint8_t*)ps_malloc(fb->len);
  if (copy) memcpy(copy, fb->buf, fb->len);
  size_t len = fb->len;
  esp_camera_fb_return(fb);
  if (!copy) return;
  frames++;
  xSemaphoreTake(evMutex, portMAX_DELAY);
  CamEvent& e = events[id % EV_MAX];
  if (e.buf) free(e.buf);
  e.id = id; e.buf = copy; e.len = len;
  xSemaphoreGive(evMutex);
  Serial.println("Anh su kien #" + String(id) + " " + tag);
}

void clearEvents() {
  xSemaphoreTake(evMutex, portMAX_DELAY);
  for (CamEvent& e : events) {
    if (e.buf) free(e.buf);
    e.buf = nullptr; e.len = 0; e.id = 0;
  }
  xSemaphoreGive(evMutex);
}

void handleEvent() {
  if (!keyOk()) return;
  long id = server.arg("i").toInt();
  uint8_t* copy = nullptr; size_t len = 0;
  xSemaphoreTake(evMutex, portMAX_DELAY);
  CamEvent& e = events[(id > 0 ? id : 0) % EV_MAX];
  if (id > 0 && e.id == id && e.buf) {
    copy = (uint8_t*)ps_malloc(e.len);
    if (copy) { memcpy(copy, e.buf, e.len); len = e.len; }
  }
  xSemaphoreGive(evMutex);
  if (!copy) { server.send(404, "text/plain", "Khong co anh"); return; }
  server.sendHeader("Cache-Control", "max-age=86400");
  server.setContentLength(len);
  server.send(200, "image/jpeg", "");
  server.sendContent((const char*)copy, len);
  free(copy);
}

// Trả lời của khóa (text): dòng đầu "seq N", mỗi dòng sau "id tag" là một sự kiện cần chụp
void applyPoll(const String& body) {
  int nl = body.indexOf('\n');
  String head = nl < 0 ? body : body.substring(0, nl);
  if (!head.startsWith("seq ")) return;
  long seq = head.substring(4).toInt();
  if (lockSeq < 0 || seq < lockSeq) {      // camera vừa bật, hoặc khóa vừa khởi động lại
    if (seq < lockSeq) clearEvents();
    lockSeq = seq;
    return;
  }
  int pos = nl + 1;
  while (nl >= 0 && pos < (int)body.length()) {
    int end = body.indexOf('\n', pos);
    if (end < 0) end = body.length();
    String line = body.substring(pos, end);
    pos = end + 1;
    int sp = line.indexOf(' ');
    if (sp <= 0) continue;
    long id = line.substring(0, sp).toInt();
    if (id > lockSeq) snapEvent(id, line.substring(sp + 1));
  }
  lockSeq = seq;
}

// Hỏi khóa mỗi 0.5 giây: vừa báo "camera còn sống", vừa nhận lệnh chụp ảnh sự kiện
void pollLock() {
  if (WiFi.status() != WL_CONNECTED || millis() - lastPoll < POLL_MS) return;
  lastPoll = millis();
  HTTPClient http;
  http.setConnectTimeout(800);
  http.setTimeout(800);
  if (!http.begin(String(LOCK_POLL_URL) + CAM_KEY)) return;
  int code = http.GET();
  if (code == 200) { lastPollOk = millis(); applyPoll(http.getString()); }
  else {
    static unsigned long lastWarn = 0;
    if (millis() - lastWarn > 3000) { lastWarn = millis(); Serial.printf("Poll khoa loi: %d (%s) RSSI=%d\n", code, HTTPClient::errorToString(code).c_str(), WiFi.RSSI()); }
  }
  http.end();
}

// Hỏi khóa ở task riêng: web server bị nghẽn vì điện thoại chậm cũng không làm camera "mất kết nối"
void pollTask(void*) {
  for (;;) { pollLock(); vTaskDelay(pdMS_TO_TICKS(20)); }
}

// (đã bỏ bộ giám sát tự nối lại WiFi / tự khởi động lại theo yêu cầu)
void watchdogPoll() {}

void handleFlash() {
  if (!keyOk()) return;
  bool on = server.arg("on") == "1";
  digitalWrite(FLASH_LED_PIN, on ? HIGH : LOW);
  server.send(200, "application/json", on ? "{\"flash\":true}" : "{\"flash\":false}");
}

void handleStatus() {
  String j = "{\"camera\":" + String(cameraOk ? "true" : "false") +
             ",\"uptime\":" + String(millis() / 1000) +
             ",\"rssi\":" + String(WiFi.RSSI()) +
             ",\"frames\":" + String(frames) + "}";
  server.send(200, "application/json", j);
}

bool initCamera() {
  camera_config_t c = {};
  c.ledc_channel = LEDC_CHANNEL_0;
  c.ledc_timer = LEDC_TIMER_0;
  c.pin_d0 = Y2_GPIO_NUM; c.pin_d1 = Y3_GPIO_NUM; c.pin_d2 = Y4_GPIO_NUM; c.pin_d3 = Y5_GPIO_NUM;
  c.pin_d4 = Y6_GPIO_NUM; c.pin_d5 = Y7_GPIO_NUM; c.pin_d6 = Y8_GPIO_NUM; c.pin_d7 = Y9_GPIO_NUM;
  c.pin_xclk = XCLK_GPIO_NUM; c.pin_pclk = PCLK_GPIO_NUM;
  c.pin_vsync = VSYNC_GPIO_NUM; c.pin_href = HREF_GPIO_NUM;
  c.pin_sccb_sda = SIOD_GPIO_NUM; c.pin_sccb_scl = SIOC_GPIO_NUM;
  c.pin_pwdn = PWDN_GPIO_NUM; c.pin_reset = RESET_GPIO_NUM;
  c.xclk_freq_hz = 20000000;
  c.pixel_format = PIXFORMAT_JPEG;
  c.frame_size = FRAMESIZE_VGA;          // 640x480: đủ nét cho nhận diện ở khoảng 0.5–1.5m
  c.jpeg_quality = 12;                   // 0-63, nhỏ = nét hơn
  c.fb_count = psramFound() ? 2 : 1;
  c.fb_location = psramFound() ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
  c.grab_mode = CAMERA_GRAB_LATEST;      // luôn lấy ảnh mới nhất, không lấy ảnh cũ trong hàng đợi
  if (!psramFound()) c.frame_size = FRAMESIZE_QVGA;

  esp_err_t err = esp_camera_init(&c);
  if (err != ESP_OK) {
    Serial.printf("Khoi dong camera loi 0x%x\n", err);
    return false;
  }
  return true;
}

// Kết nối lại WiFi mà không chặn chương trình (khóa có thể khởi động sau camera)
void keepWifi() {
  if (WiFi.status() == WL_CONNECTED) return;
  if (millis() - lastWifiTry < 5000) return;
  lastWifiTry = millis();
  Serial.println("Dang ket noi WiFi SmartLock-ESP32...");
  WiFi.disconnect();
  WiFi.begin(WIFI_SSID, WIFI_PASS);
}

void setup() {
  Serial.begin(115200);
  pinMode(FLASH_LED_PIN, OUTPUT);
  digitalWrite(FLASH_LED_PIN, LOW);

  evMutex = xSemaphoreCreateMutex();
  cameraOk = initCamera();

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.config(CAM_IP, GATEWAY, SUBNET);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  lastWifiTry = millis();

  server.on("/", HTTP_GET, handleView);
  server.on("/capture", HTTP_GET, handleCapture);
  server.on("/event", HTTP_GET, handleEvent);
  server.on("/flash", HTTP_GET, handleFlash);
  server.on("/status", HTTP_GET, handleStatus);
  server.begin();
  Serial.println("Camera: http://192.168.4.50/?key=" + String(CAM_KEY));
  xTaskCreatePinnedToCore(pollTask, "pollTask", 8192, nullptr, 1, nullptr, 0);
}

void loop() {
  keepWifi();
  server.handleClient();
  watchdogPoll();
}

extern const char VIEW_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html lang="vi"><head><meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>SmartLock Camera</title>
<style>
html{background:#0b0d11}body{margin:0;padding:16px;font-family:system-ui,sans-serif;color:#e7ecf2;background:#0b0d11}
.wrap{max-width:660px;margin:0 auto}h1{font-size:16px;margin:0 0 12px}
img{display:block;width:100%;height:auto;border-radius:12px;border:1px solid #242c37;background:#151a21}
p{font-size:13px;color:#8a95a6;margin:10px 0 0}
</style></head><body><div class="wrap">
<h1>📷 SmartLock Camera</h1><img id="v" alt="Camera">
<p>Ảnh tự làm mới mỗi 0.5 giây. Máy chủ AI lấy ảnh từ /capture.</p>
</div><script>
const k = new URLSearchParams(location.search).get('key') || '';
const v = document.getElementById('v');
function next(){ v.src = '/capture?key=' + encodeURIComponent(k) + '&t=' + Date.now(); }
v.onload = () => setTimeout(next, 500); v.onerror = () => setTimeout(next, 2000); next();
</script></body></html>
)rawliteral";
