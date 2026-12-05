#pragma once
#include "Arduino.h"
enum HTTPMethod { HTTP_GET, HTTP_POST };
class WebServer {
 public:
  std::map<std::string, std::function<void()>> routes;
  std::function<void()> notFound;
  std::map<std::string, std::string> args, headers;
  int code = 0; std::string type, body;
  struct Cl { IPAddress remoteIP() { return IPAddress(192, 168, 4, 2); } };
  Cl client() { return Cl(); }
  WebServer(int) {}
  void on(const char* p, HTTPMethod m, std::function<void()> f) { routes[std::string(m == HTTP_GET ? "GET " : "POST ") + p] = f; }
  void onNotFound(std::function<void()> f) { notFound = f; }
  void begin() {}
  void handleClient() {}
  String arg(const char* k) { auto it = args.find(k); return it == args.end() ? String("") : String(it->second); }
  void sendHeader(const char* k, const char* v) { headers[k] = v; }
  void send(int c, const char* t, const String& b) { code = c; type = t; body = b.s; }
  void send(int c, const char* t, const char* b) { code = c; type = t; body = b; }
  void send_P(int c, const char* t, const char* b) { send(c, t, b); }
  // gọi một đường dẫn như trình duyệt
  bool request(const std::string& method, const std::string& path) {
    code = 0; body.clear(); headers.clear();
    auto it = routes.find(method + " " + path);
    if (it != routes.end()) { it->second(); return true; }
    if (notFound) notFound();
    return false;
  }
};
