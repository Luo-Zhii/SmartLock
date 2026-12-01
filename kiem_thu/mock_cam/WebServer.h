#pragma once
#include "Arduino.h"
enum HTTPMethod { HTTP_GET, HTTP_POST };
class WebServer {
 public:
  std::map<std::string, std::function<void()>> routes; std::map<std::string, std::string> args;
  int code = 0; std::string type, body; size_t clen = 0;
  WebServer(int) {}
  void on(const char* p, HTTPMethod, std::function<void()> f) { routes[p] = f; }
  void begin() {} void handleClient() {}
  String arg(const char* k) { auto it = args.find(k); return it == args.end() ? String("") : String(it->second); }
  void sendHeader(const char*, const char*) {}
  void setContentLength(size_t n) { clen = n; }
  void send(int c, const char* t, const String& b) { code = c; type = t; body = b.s; }
  void send(int c, const char* t, const char* b) { code = c; type = t; body = b; }
  void send_P(int c, const char* t, const char* b) { send(c, t, b); }
  void sendContent(const char* b, size_t n) { body.append(b, n); }
  void request(const std::string& p) { code = 0; body.clear(); clen = 0; routes[p](); }
};
