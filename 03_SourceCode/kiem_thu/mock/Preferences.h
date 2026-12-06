#pragma once
#include "Arduino.h"
// Flash NVS giả: lưu ra file (biến môi trường PREFS_FILE) để mô phỏng khởi động lại mà không mất dữ liệu.
class Preferences {
 public:
  std::map<std::string, std::string> kv;
  std::string file;
  void load() { kv.clear(); FILE* f = fopen(file.c_str(), "rb"); if (!f) return; char k[64]; unsigned n;
    while (fscanf(f, "%63s %u ", k, &n) == 2) { std::string v(n, '\0'); if (n) fread(&v[0], 1, n, f); fgetc(f); kv[k] = v; } fclose(f); }
  void save() { FILE* f = fopen(file.c_str(), "wb"); for (auto& p : kv) { fprintf(f, "%s %u ", p.first.c_str(), (unsigned)p.second.size()); fwrite(p.second.data(), 1, p.second.size(), f); fputc('\n', f); } fclose(f); }
  bool begin(const char*, bool) { const char* e = getenv("PREFS_FILE"); file = e ? e : "/tmp/prefs.bin"; load(); return true; }
  bool isKey(const char* k) { return kv.count(k) > 0; }
  bool remove(const char* k) { kv.erase(k); save(); return true; }
  size_t getBytesLength(const char* k) { return kv.count(k) ? kv[k].size() : 0; }
  size_t getBytes(const char* k, void* buf, size_t n) { if (!kv.count(k)) return 0; size_t m = std::min(n, kv[k].size()); memcpy(buf, kv[k].data(), m); return m; }
  size_t putBytes(const char* k, const void* buf, size_t n) { kv[k] = std::string((const char*)buf, n); save(); return n; }
  String getString(const char* k, const char* d) { return kv.count(k) ? String(kv[k]) : String(d); }
  size_t putString(const char* k, const String& v) { kv[k] = v.s; save(); return v.length(); }
  uint8_t getUChar(const char* k, uint8_t d) { return kv.count(k) && kv[k].size() == 1 ? (uint8_t)kv[k][0] : d; }
  size_t putUChar(const char* k, uint8_t v) { kv[k] = std::string(1, (char)v); save(); return 1; }
  bool getBool(const char* k, bool d) { return kv.count(k) && kv[k].size() == 1 ? kv[k][0] != 0 : d; }
  size_t putBool(const char* k, bool v) { kv[k] = std::string(1, v ? 1 : 0); save(); return 1; }
};
