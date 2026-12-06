// Bộ giả lập tối thiểu các API Arduino/ESP32 mà smartlock.ino dùng, để chạy logic trên máy tính.
#pragma once
#include <string>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstdarg>
#include <cctype>
#include <map>
#include <vector>
#include <functional>
#include <algorithm>
#define PROGMEM
#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define ESP_ARDUINO_VERSION_MAJOR 3

class String {
 public:
  std::string s;
  String() {}
  String(const char* c) : s(c ? c : "") {}
  String(const std::string& x) : s(x) {}
  String(char c) : s(1, c) {}
  String(int v) : s(std::to_string(v)) {}
  String(unsigned int v) : s(std::to_string(v)) {}
  String(long v) : s(std::to_string(v)) {}
  String(unsigned long v) : s(std::to_string(v)) {}
  size_t length() const { return s.size(); }
  const char* c_str() const { return s.c_str(); }
  void reserve(size_t n) { s.reserve(n); }
  char operator[](size_t i) const { return i < s.size() ? s[i] : 0; }
  void trim() {
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) a++;
    while (b > a && isspace((unsigned char)s[b - 1])) b--;
    s = s.substr(a, b - a);
  }
  void toLowerCase() { for (auto& c : s) c = (char)tolower((unsigned char)c); }
  int indexOf(char c) const { auto p = s.find(c); return p == std::string::npos ? -1 : (int)p; }
  String substring(size_t a) const { return a >= s.size() ? String() : String(s.substr(a)); }
  String substring(size_t a, size_t b) const { if (a >= s.size()) return String(); return String(s.substr(a, b - a)); }
  int indexOf(char c, size_t from) const { auto p = s.find(c, from); return p == std::string::npos ? -1 : (int)p; }
  bool startsWith(const char* p) const { return s.rfind(p, 0) == 0; }
  long toInt() const { return atol(s.c_str()); }
  String& operator+=(const String& o) { s += o.s; return *this; }
  String& operator+=(const char* o) { s += o; return *this; }
  String& operator+=(char c) { s += c; return *this; }
  bool operator==(const String& o) const { return s == o.s; }
  bool operator==(const char* o) const { return s == o; }
  bool operator!=(const String& o) const { return s != o.s; }
  bool operator!=(const char* o) const { return s != o; }
};
inline String operator+(const String& a, const String& b) { return String(a.s + b.s); }
inline String operator+(const String& a, const char* b) { return String(a.s + b); }
inline String operator+(const char* a, const String& b) { return String(std::string(a) + b.s); }
inline String operator+(const String& a, char b) { return String(a.s + b); }

// ---- thời gian + GPIO giả
extern unsigned long g_ms;
inline unsigned long millis() { return g_ms; }
extern int g_level[64];
extern int g_mode[64];
extern int g_tone;  // tần số đang kêu, 0 = im
inline void pinMode(int p, int m) { g_mode[p] = m; if (m == INPUT_PULLUP) g_level[p] = HIGH; }
inline void digitalWrite(int p, int v) { g_level[p] = v ? 1 : 0; }
inline int digitalRead(int p) { return g_level[p]; }
inline void tone(int, unsigned f) { g_tone = (int)f; }
inline void noTone(int) { g_tone = 0; }
inline bool isDigit(char c) { return c >= '0' && c <= '9'; }
inline bool isAlphaNumeric(char c) { return isalnum((unsigned char)c) != 0; }

// ---- Serial giả
struct IPAddress { int a, b, c, d; IPAddress(int A = 0, int B = 0, int C = 0, int D = 0) : a(A), b(B), c(C), d(D) {}
  operator bool() const { return a || b || c || d; }
  String toString() const { char x[32]; snprintf(x, 32, "%d.%d.%d.%d", a, b, c, d); return String(x); } };
struct SerialMock {
  std::string in, out;
  void begin(int) {}
  void print(const char* x) { out += x; }
  void print(const String& x) { out += x.s; }
  void print(const IPAddress& ip) { char b[32]; snprintf(b, 32, "%d.%d.%d.%d", ip.a, ip.b, ip.c, ip.d); out += b; }
  void println() { out += "\n"; }
  void println(const char* x) { out += x; out += "\n"; }
  void println(const String& x) { out += x.s; out += "\n"; }
  void println(const IPAddress& ip) { print(ip); out += "\n"; }
  int printf(const char* f, ...) { char b[512]; va_list ap; va_start(ap, f); int n = vsnprintf(b, sizeof b, f, ap); va_end(ap); out += b; return n; }
  int available() { return (int)in.size(); }
  int read() { if (in.empty()) return -1; char c = in[0]; in.erase(0, 1); return (unsigned char)c; }
};
extern SerialMock Serial;
