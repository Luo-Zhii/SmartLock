#pragma once
#include "Arduino.h"
// Giả lập HTTPClient: trả lời của khóa cho /cam/poll đặt ở g_poll_body
extern std::string g_poll_body; extern int g_poll_code;
class HTTPClient {
 public:
  void setConnectTimeout(int) {} void setTimeout(int) {}
  bool begin(const String&) { return true; }
  int GET() { return g_poll_code; }
  String getString() { return String(g_poll_body); }
  void end() {}
};
