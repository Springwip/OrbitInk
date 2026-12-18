#pragma once

#include <cstdint>

// A stack of scopes, per task, each lending one kept connection (a Session: any type with
// reset()) to the requests made on that task while it lives (beta.4 J3-2). Scopes nest,
// the innermost is used; one that ends out of order (a screen replaced by the next one
// after it started) is unlinked from wherever it sits. Tag separates unrelated stacks.
//
// A scope held across a screen's whole visit must not keep its connection while the
// screen is idle: releaseIfIdle() drops it once no request used it for a while. Times are
// passed in (millis() on the device) so that the host tests drive them.
template <typename Session, typename Tag>
class SessionScope {
 public:
  SessionScope() : previous_(top()) { top() = this; }
  ~SessionScope() {
    if (top() == this) {
      top() = previous_;
      return;
    }
    for (SessionScope* scope = top(); scope != nullptr; scope = scope->previous_) {
      if (scope->previous_ == this) {
        scope->previous_ = previous_;
        return;
      }
    }
  }
  SessionScope(const SessionScope&) = delete;
  SessionScope& operator=(const SessionScope&) = delete;

  // Frees this scope's kept connection and its buffers until the next request.
  void release() { session_.reset(); }

  // The innermost scope's session for a request made now, or nullptr outside any scope.
  static Session* use(const uint32_t nowMs) {
    SessionScope* scope = top();
    if (scope == nullptr) return nullptr;
    scope->lastUseMs_ = nowMs;
    scope->used_ = true;
    return &scope->session_;
  }

  // Marks the end of a request (a long one must not look idle as it returns).
  static void touch(const uint32_t nowMs) {
    if (top() != nullptr) top()->lastUseMs_ = nowMs;
  }

  // Frees the innermost scope's connection, if any: for work that needs its heap.
  static void releaseCurrent() {
    if (top() != nullptr) top()->release();
  }

  // Frees the innermost scope's connection when no request used it for idleMs.
  static void releaseIfIdle(const uint32_t nowMs, const uint32_t idleMs) {
    SessionScope* scope = top();
    if (scope == nullptr || !scope->used_ || static_cast<uint32_t>(nowMs - scope->lastUseMs_) < idleMs) return;
    scope->used_ = false;
    scope->release();
  }

 private:
  static SessionScope*& top() {
    thread_local SessionScope* innermost = nullptr;
    return innermost;
  }

  Session session_;
  SessionScope* previous_;
  uint32_t lastUseMs_ = 0;
  bool used_ = false;
};
