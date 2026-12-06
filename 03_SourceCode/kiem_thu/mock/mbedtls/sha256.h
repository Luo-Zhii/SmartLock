#pragma once
#include <openssl/sha.h>
inline int mbedtls_sha256(const unsigned char* in, size_t n, unsigned char* out, int) { SHA256(in, n, out); return 0; }
