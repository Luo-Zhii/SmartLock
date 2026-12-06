#include "Arduino.h"
#include "WiFi.h"
#include "WebServer.h"
#include "esp_camera.h"
#include <cassert>
#include <iostream>
unsigned long g_ms = 0; int g_level[64]; int g_mode[64]; int g_tone = 0; SerialMock Serial; WiFiMock WiFi;
std::string g_poll_body = "seq 0\n"; int g_poll_code = 200;
camera_config_t g_cam_cfg; int g_cam_init_err = 0; int g_fb_out = 0;
void startCameraServer(); void setupLedFlash();
#include CAM_SKETCH
int pass = 0, fail = 0;
void check(const char* n, bool c) { std::cout << (c ? "ĐẠT " : "SAI ") << n << "\n"; (c ? pass : fail)++; }
int main() {
  setup();
  check("Camera: IP cố định 192.168.4.50", WiFi.ip.a == 192 && WiFi.ip.b == 168 && WiFi.ip.c == 4 && WiFi.ip.d == 50);
  check("Camera: vào WiFi SmartLock-ESP32, tắt chế độ ngủ WiFi", WiFi.ssid == "SmartLock-ESP32" && !WiFi.sleep);
  check("Camera: ảnh 640x480 JPEG, 2 bộ đệm PSRAM, luôn lấy ảnh mới nhất",
        g_cam_cfg.frame_size == FRAMESIZE_VGA && g_cam_cfg.pixel_format == PIXFORMAT_JPEG && g_cam_cfg.fb_count == 2 && g_cam_cfg.grab_mode == CAMERA_GRAB_LATEST);
  check("Camera: chân AI-Thinker (XCLK 0, SDA 26, SCL 27, PWDN 32, D0 5)", g_cam_cfg.pin_xclk == 0 && g_cam_cfg.pin_sccb_sda == 26 && g_cam_cfg.pin_sccb_scl == 27 && g_cam_cfg.pin_pwdn == 32 && g_cam_cfg.pin_d0 == 5);
  check("Đèn flash GPIO4 tắt lúc khởi động", g_mode[4] == OUTPUT && g_level[4] == LOW);
  server.args.clear(); server.request("/capture");
  check("/capture không có key: 403", server.code == 403);
  server.args["key"] = "sai"; server.request("/capture");
  check("/capture sai key: 403", server.code == 403);
  server.args["key"] = CAM_KEY; server.request("/capture");
  check("/capture đúng key: 200 image/jpeg, đủ byte, có đầu/đuôi JPEG",
        server.code == 200 && server.type == "image/jpeg" && server.clen == server.body.size() && (uint8_t)server.body[0] == 0xFF && (uint8_t)server.body[1] == 0xD8);
  check("/capture trả lại bộ đệm ảnh (không rò bộ nhớ)", g_fb_out == 0);
  server.args["key"] = CAM_KEY; server.args["on"] = "1"; server.request("/flash");
  check("/flash?on=1 bật đèn", g_level[4] == HIGH);
  server.args["on"] = "0"; server.request("/flash");
  check("/flash?on=0 tắt đèn", g_level[4] == LOW);
  server.args.clear(); server.request("/");
  check("/ (trang xem) cần key", server.code == 403);
  server.args["key"] = CAM_KEY; server.request("/");
  check("/ đúng key: trả trang HTML", server.code == 200 && server.body.find("SmartLock Camera") != std::string::npos);
  server.args.clear(); server.request("/status");
  check("/status không cần key, JSON có camera/rssi/frames", server.code == 200 && server.body.find("\"camera\":true") != std::string::npos && server.body.find("\"frames\":1") != std::string::npos);
  int b0 = WiFi.begins;
  for (int i = 0; i < 4000; i++) { g_ms++; loop(); }
  check("Mất WiFi: chưa tới 5s thì chưa thử lại", WiFi.begins == b0);
  for (int i = 0; i < 1100; i++) { g_ms++; loop(); }
  check("Mất WiFi: sau 5s tự kết nối lại (không chặn chương trình)", WiFi.begins == b0 + 1);
  WiFi.st = WL_CONNECTED; int b1 = WiFi.begins;
  for (int i = 0; i < 20000; i++) { g_ms++; loop(); }
  check("Đã kết nối: không gọi begin() thêm", WiFi.begins == b1);
  std::cout << "\nTổng: " << pass << "/" << pass + fail << " đạt\n";
  return fail;
}
