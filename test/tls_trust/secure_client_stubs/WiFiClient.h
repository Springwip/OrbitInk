#pragma once
// Host stub: each connect() opens a session with a test TLS server (TestTlsServer, defined
// by the test) over memory buffers; the server runs whenever the client writes or reads.
#include <Client.h>

#include <string>

struct TestTlsSession;
TestTlsSession* testTlsOpen(const char* host);
void testTlsClose(TestTlsSession* session);
void testTlsClientWrites(TestTlsSession* session, const uint8_t* data, size_t size);
std::string& testTlsToClient(TestTlsSession* session);

class WiFiClient : public Client {
 public:
  ~WiFiClient() override { stop(); }
  void setConnectionTimeout(unsigned long) {}
  int connect(IPAddress, uint16_t) override { return 0; }
  int connect(const char* host, uint16_t) override {
    stop();
    session_ = testTlsOpen(host);
    return session_ != nullptr;
  }
  size_t write(uint8_t b) override { return write(&b, 1); }
  size_t write(const uint8_t* buf, size_t size) override {
    if (!session_) return 0;
    testTlsClientWrites(session_, buf, size);
    return size;
  }
  int available() override { return session_ ? static_cast<int>(testTlsToClient(session_).size()) : 0; }
  int read() override {
    uint8_t b;
    return read(&b, 1) == 1 ? b : -1;
  }
  int read(uint8_t* buf, size_t size) override {
    if (!session_) return -1;
    std::string& in = testTlsToClient(session_);
    const size_t n = size < in.size() ? size : in.size();
    memcpy(buf, in.data(), n);
    in.erase(0, n);
    return static_cast<int>(n);
  }
  int peek() override { return -1; }
  void flush() override {}
  void stop() override {
    if (session_) testTlsClose(session_);
    session_ = nullptr;
  }
  uint8_t connected() override { return session_ != nullptr; }
  operator bool() override { return connected(); }

 private:
  TestTlsSession* session_ = nullptr;
};
