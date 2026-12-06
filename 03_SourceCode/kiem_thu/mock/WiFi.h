#pragma once
#include "Arduino.h"
enum { WIFI_POWER_11dBm = 44 };
struct WiFiMock {
  void setTxPower(int) {}
  std::string mode;
  bool softAP(const char* s, const char*, int = 1, int = 0, int = 4) { mode = std::string("AP:") + s; return true; }
  IPAddress softAPIP() { return {192, 168, 4, 1}; }
  void begin(const char* s, const char*, int = 0) { mode = std::string("STA:") + s; }
};
extern WiFiMock WiFi;
