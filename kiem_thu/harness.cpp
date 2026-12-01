// Chạy nguyên văn smartlock.ino trên máy tính. Lệnh qua stdin, mỗi lệnh kết thúc bằng dòng "OK".
#include "Arduino.h"
#include "WiFi.h"
#include "WebServer.h"
#include "Preferences.h"
#include <iostream>
#include <sstream>
unsigned long g_ms = 0;
int g_level[64];
int g_mode[64];
int g_tone = 0;
SerialMock Serial;
WiFiMock WiFi;
#include SKETCH

static std::string urldecode(const std::string& x) {
  std::string o;
  for (size_t i = 0; i < x.size(); i++) {
    if (x[i] == '+') o += ' ';
    else if (x[i] == '%' && i + 2 < x.size()) { o += (char)strtol(x.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; }
    else o += x[i];
  }
  return o;
}
static std::string esc(const std::string& s) { std::string o; for (char c : s) { if (c == '\\') o += "\\\\"; else if (c == '\n') o += "\\n"; else o += c; } return o; }

int main() {
  setup();
  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream is(line);
    std::string cmd; is >> cmd;
    if (cmd == "tick") {                     // tick N : chạy loop() mỗi 1ms trong N ms
      unsigned long n; is >> n;
      for (unsigned long i = 0; i < n; i++) { g_ms++; loop(); }
    } else if (cmd == "req") {               // req GET /status   |  req POST /unlock pin=1234&x=y
      std::string m, p, q; is >> m >> p; std::getline(is, q);
      if (!q.empty() && q[0] == ' ') q.erase(0, 1);
      server.args.clear();
      std::stringstream qs(q); std::string kv;
      while (std::getline(qs, kv, '&')) { auto e = kv.find('='); if (e != std::string::npos) server.args[urldecode(kv.substr(0, e))] = urldecode(kv.substr(e + 1)); }
      server.request(m, p);
      std::cout << "RESP " << server.code << " " << esc(server.body) << "\n";
      loop();
    } else if (cmd == "gpio") {              // gpio PIN LEVEL : đặt mức chân vào (nút, PIR)
      int p, v; is >> p >> v; g_level[p] = v;
    } else if (cmd == "serial") {            // serial <dòng lệnh>
      std::string rest; std::getline(is, rest); if (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
      Serial.in += rest + "\n"; loop();
    } else if (cmd == "out") {               // mức các chân ra
      std::cout << "OUT red=" << g_level[PIN_LED_RED] << " green=" << g_level[PIN_LED_GREEN] << " yellow=" << g_level[PIN_LED_YELLOW]
                << " relay_lock=" << g_level[PIN_RELAY_LOCK] << " relay_alarm=" << g_level[PIN_RELAY_ALARM] << " tone=" << g_tone
                << " ms=" << g_ms << "\n";
    } else if (cmd == "gnd") {               // chân GND phụ phải là OUTPUT LOW
      for (int p : GND_PINS) std::cout << "GND " << p << " mode=" << g_mode[p] << " level=" << g_level[p] << "\n";
    } else if (cmd == "ser") {               // lấy toàn bộ chữ đã in ra Serial
      std::cout << "SER " << esc(Serial.out) << "\n"; Serial.out.clear();
    } else if (cmd == "wifi") {
      std::cout << "WIFI " << WiFi.mode << "\n";
    }
    std::cout << "OK" << std::endl;
  }
}
