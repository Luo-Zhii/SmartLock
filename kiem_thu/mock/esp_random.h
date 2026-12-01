#pragma once
#include <cstdlib>
#include <cstddef>
#include <cstdint>
inline void esp_fill_random(void* b, size_t n) { FILE* f = fopen("/dev/urandom", "rb"); fread(b, 1, n, f); fclose(f); }
