#pragma once
#include "Arduino.h"
#define WIFI_STA 1
#define WL_CONNECTED 3
struct WiFiMock {
  int st = 0, begins = 0; std::string ssid; bool sleep = true; IPAddress ip{0,0,0,0};
  void mode(int) {} void setSleep(bool s) { sleep = s; } void config(IPAddress a, IPAddress, IPAddress) { ip = a; }
  void begin(const char* s, const char*) { ssid = s; begins++; } void disconnect() {} int status() { return st; } int RSSI() { return -55; }
};
extern WiFiMock WiFi;
