#pragma once
// Test certificates of fixtures/ (make_fixtures.py), shared by the TlsTrust and SecureClient tests.
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace test_certificates {

inline std::vector<uint8_t> fixture(const std::string& name) {
  std::ifstream in(std::string(TLS_TRUST_FIXTURES) + "/" + name, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

inline std::string pem(const std::vector<uint8_t>& der) {
  static const char* digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string base64;
  for (size_t i = 0; i < der.size(); i += 3) {
    const uint32_t n =
        der[i] << 16 | (i + 1 < der.size() ? der[i + 1] << 8 : 0) | (i + 2 < der.size() ? der[i + 2] : 0);
    base64 += digits[n >> 18 & 63];
    base64 += digits[n >> 12 & 63];
    base64 += i + 1 < der.size() ? digits[n >> 6 & 63] : '=';
    base64 += i + 2 < der.size() ? digits[n & 63] : '=';
  }
  std::string out = "-----BEGIN CERTIFICATE-----\n";
  for (size_t i = 0; i < base64.size(); i += 64) out += base64.substr(i, 64) + "\n";
  return out + "-----END CERTIFICATE-----\n";
}

}  // namespace test_certificates
