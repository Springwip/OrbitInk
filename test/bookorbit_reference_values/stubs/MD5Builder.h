#pragma once
// RFC 1321, enough of the ESP32 core's MD5Builder for the code under test.
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>

class String : public std::string {
 public:
  using std::string::string;
};

class MD5Builder {
 public:
  void begin() { bytes.clear(); }
  void add(const char* text) { bytes += text; }
  void add(const uint8_t* data, const size_t length) { bytes.append(reinterpret_cast<const char*>(data), length); }
  void calculate() {
    static constexpr int SHIFTS[4][4] = {{7, 12, 17, 22}, {5, 9, 14, 20}, {4, 11, 16, 23}, {6, 10, 15, 21}};
    const uint64_t bits = bytes.size() * 8;
    bytes += '\x80';
    while (bytes.size() % 64 != 56) bytes += '\0';
    for (int i = 0; i < 8; i++) bytes += static_cast<char>(bits >> (8 * i));
    state = {0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u};
    for (size_t block = 0; block < bytes.size(); block += 64) {
      auto [a, b, c, d] = state;
      for (int i = 0; i < 64; i++) {
        const int round = i / 16;
        const uint32_t mix = round == 0   ? (b & c) | (~b & d)
                             : round == 1 ? (d & b) | (~d & c)
                             : round == 2 ? b ^ c ^ d
                                          : c ^ (b | ~d);
        const int word = round == 0 ? i : round == 1 ? (5 * i + 1) % 16 : round == 2 ? (3 * i + 5) % 16 : (7 * i) % 16;
        uint32_t value = 0;
        for (int k = 3; k >= 0; k--) value = value << 8 | static_cast<uint8_t>(bytes[block + word * 4 + k]);
        const auto sine = static_cast<uint32_t>(std::floor(std::fabs(std::sin(i + 1.0)) * 4294967296.0));
        const uint32_t next = b + std::rotl(a + mix + sine + value, SHIFTS[round][i % 4]);
        a = d;
        d = c;
        c = b;
        b = next;
      }
      state = {state[0] + a, state[1] + b, state[2] + c, state[3] + d};
    }
  }
  String toString() const {
    String hex;
    for (const uint32_t part : state) {
      for (int i = 0; i < 4; i++) {
        hex += "0123456789abcdef"[part >> (8 * i + 4) & 15];
        hex += "0123456789abcdef"[part >> (8 * i) & 15];
      }
    }
    return hex;
  }

 private:
  std::string bytes;
  std::array<uint32_t, 4> state{};
};
