#pragma once
#include <openssl/hmac.h>
#include <openssl/evp.h>
typedef int mbedtls_md_type_t;
#define MBEDTLS_MD_SHA256 6
inline const void* mbedtls_md_info_from_type(int) { return nullptr; }
inline int mbedtls_md_hmac(const void*, const unsigned char* k, size_t kl, const unsigned char* m, size_t ml, unsigned char* out) {
  unsigned int ol = 32; HMAC(EVP_sha256(), k, (int)kl, m, ml, out, &ol); return 0; }
