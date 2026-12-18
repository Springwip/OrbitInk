// SessionScope (beta.4 J3-2): the kept BookOrbit connection of a catalog visit or a sync.
// Nesting, a scope that ends out of order, release, the idle drop of a screen's scope, and
// the per-task isolation (a request from another task never borrows the connection).
#include <gtest/gtest.h>

#include <thread>

#include "SessionScope.h"

namespace {

// Stands for HttpDownloader::Session: counts resets, the only call a scope makes.
struct FakeSession {
  int resets = 0;
  void reset() { ++resets; }
};
struct Tag;
using Scope = SessionScope<FakeSession, Tag>;

}  // namespace

TEST(SessionScope, NoScopeLendsNoSession) {
  EXPECT_EQ(Scope::use(0), nullptr);
  Scope::releaseCurrent();  // nothing to release, nothing breaks
  Scope::releaseIfIdle(100000, 3000);
}

TEST(SessionScope, TheInnermostScopeLendsItsSession) {
  Scope outer;
  FakeSession* outerSession = Scope::use(0);
  ASSERT_NE(outerSession, nullptr);
  {
    Scope inner;
    FakeSession* innerSession = Scope::use(0);
    ASSERT_NE(innerSession, nullptr);
    EXPECT_NE(innerSession, outerSession);
  }
  EXPECT_EQ(Scope::use(0), outerSession);
}

TEST(SessionScope, AScopeEndingOutOfOrderIsUnlinked) {
  // A screen replaced by the next one: the first scope ends after the second began.
  auto* first = new Scope;
  FakeSession* firstSession = Scope::use(0);
  auto* second = new Scope;
  FakeSession* secondSession = Scope::use(0);
  ASSERT_NE(firstSession, secondSession);
  delete first;
  EXPECT_EQ(Scope::use(0), secondSession);
  delete second;
  EXPECT_EQ(Scope::use(0), nullptr);  // never the freed first scope
}

TEST(SessionScope, AMiddleScopeEndingKeepsTheOthersLinked) {
  Scope bottom;
  FakeSession* bottomSession = Scope::use(0);
  auto* middle = new Scope;
  {
    Scope top;
    delete middle;
    EXPECT_NE(Scope::use(0), bottomSession);
  }
  EXPECT_EQ(Scope::use(0), bottomSession);
}

TEST(SessionScope, ReleaseResetsOnlyTheInnermostSession) {
  Scope outer;
  FakeSession* outerSession = Scope::use(0);
  Scope inner;
  FakeSession* innerSession = Scope::use(0);
  Scope::releaseCurrent();
  EXPECT_EQ(innerSession->resets, 1);
  EXPECT_EQ(outerSession->resets, 0);
}

TEST(SessionScope, AnIdleScreenGivesItsConnectionBack) {
  Scope scope;
  FakeSession* session = Scope::use(1000);
  Scope::releaseIfIdle(3999, 3000);  // 2.999 s since the request: kept
  EXPECT_EQ(session->resets, 0);
  Scope::touch(5000);  // a long request ended at 5 s: counted from its end
  Scope::releaseIfIdle(7999, 3000);
  EXPECT_EQ(session->resets, 0);
  Scope::releaseIfIdle(8000, 3000);
  EXPECT_EQ(session->resets, 1);
  // Released once: no request since, nothing more to drop.
  Scope::releaseIfIdle(20000, 3000);
  EXPECT_EQ(session->resets, 1);
  // A scope never used is not "idle": it holds no connection to drop.
  Scope unused;
  Scope::releaseIfIdle(50000, 3000);
  EXPECT_EQ(Scope::use(50000)->resets, 0);
}

TEST(SessionScope, IdleTimeSurvivesTheMillisWrap) {
  Scope scope;
  FakeSession* session = Scope::use(0xFFFFF000u);
  Scope::releaseIfIdle(0x00000100u, 3000);  // 4.352 s later, across the wrap
  EXPECT_EQ(session->resets, 1);
}

TEST(SessionScope, AnotherTaskNeverBorrowsTheConnection) {
  Scope scope;
  ASSERT_NE(Scope::use(0), nullptr);
  FakeSession* seen = reinterpret_cast<FakeSession*>(1);
  std::thread other([&seen] { seen = Scope::use(0); });
  other.join();
  EXPECT_EQ(seen, nullptr);
}
