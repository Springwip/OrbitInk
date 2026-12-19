#pragma once
// The page-stats endpoint as a script: each call takes the next answer (OK once the script
// runs out) and records what it was sent.
#include <cstddef>
#include <string>
#include <vector>

#include "BookOrbitStatsQueue.h"

class BookOrbitSyncClient {
 public:
  enum Error { OK = 0, SERVER_ERROR = 1 };
  struct Answer {
    Error result;
    int httpCode;
  };
  static inline int lastHttpCode = 0;
  static inline std::vector<Answer> script;
  static inline std::vector<BookOrbitStatEvent> received;
  static inline size_t calls = 0;
  static Error uploadPageStats(const std::string&, const std::string&, const BookOrbitStatEvent* events, size_t n) {
    const Answer answer = calls < script.size() ? script[calls] : Answer{OK, 200};
    calls++;
    lastHttpCode = answer.httpCode;
    if (answer.result == OK) received.insert(received.end(), events, events + n);
    return answer.result;
  }
  static void reset() {
    lastHttpCode = 0;
    script.clear();
    received.clear();
    calls = 0;
  }
};
