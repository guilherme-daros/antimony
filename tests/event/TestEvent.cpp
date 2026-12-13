#include <filesystem>
#include <iterator>
#include <string>
#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <csignal>
#include <stdexcept>
#include <thread>

#include "event/Listen.hpp"
#include "event/Notifier.hpp"
#include "system/SignalManager.hpp"

namespace {

struct TestEventA {
  virtual void onTestEventA(int x) = 0;
  void operator()(int x) { onTestEventA(x); }
};

struct TestEventB {
  virtual void onTestEventB(int a, int b) = 0;
  void operator()(int a, int b) { onTestEventB(a, b); }
};

class SyncReceiver final : public sb::event::Listen<TestEventA, TestEventB> {
 public:
  SyncReceiver() : Listen(this) {}
  ~SyncReceiver() {
    Listen::Wait();
    Listen::StopListening();
  }

  void onTestEventA(int x) override { sum_a.fetch_add(x, std::memory_order_relaxed); }
  void onTestEventB(int a, int b) override { sum_b.fetch_add(a + b, std::memory_order_relaxed); }

  std::atomic<int> sum_a{0};
  std::atomic<int> sum_b{0};
};

class ThrowingReceiver final : public sb::event::Listen<TestEventA> {
 public:
  ThrowingReceiver() : Listen(this) {}
  ~ThrowingReceiver() {
    Listen::Wait();
    Listen::StopListening();
  }

  void onTestEventA(int) override { throw std::runtime_error("intentional listener failure"); }
};

class Usr1Receiver final : public sb::event::Listen<sb::system::Signal::SIGUSR1> {
 public:
  Usr1Receiver() : Listen(this) {}
  ~Usr1Receiver() {
    Listen::Wait();
    Listen::StopListening();
  }

  void onSIGUSR1() override { count.fetch_add(1, std::memory_order_relaxed); }

  std::atomic<int> count{0};
};

}  // namespace

TEST(EventNotifierTest, SyncAsyncMultipleEventsAndRaiiUnregister) {
  {
    SyncReceiver r1;
    SyncReceiver r2;

    sb::event::NotifySync<TestEventA>(10);
    EXPECT_EQ(r1.sum_a.load(), 10);
    EXPECT_EQ(r2.sum_a.load(), 10);

    sb::event::Notify<TestEventA>(5);
    sb::event::Notify<TestEventB>(3, 4);
    sb::event::Listener<TestEventA>::Wait();
    sb::event::Listener<TestEventB>::Wait();

    EXPECT_EQ(r1.sum_a.load(), 15);
    EXPECT_EQ(r2.sum_a.load(), 15);
    EXPECT_EQ(r1.sum_b.load(), 7);
    EXPECT_EQ(r2.sum_b.load(), 7);
  }

  // Both receivers destroyed -> notify list should be empty and safe to notify
  EXPECT_TRUE(sb::event::Listener<TestEventA>::notify_list().empty());
  EXPECT_TRUE(sb::event::Listener<TestEventB>::notify_list().empty());
  sb::event::NotifySync<TestEventA>(99);
}

TEST(EventNotifierTest, ExceptionInOneListenerDoesNotBreakOthers) {
  ThrowingReceiver bad;
  SyncReceiver good;

  EXPECT_NO_THROW(sb::event::NotifySync<TestEventA>(7));
  EXPECT_EQ(good.sum_a.load(), 7);

  EXPECT_NO_THROW(sb::event::Notify<TestEventA>(8));
  EXPECT_NO_THROW(sb::event::Listener<TestEventA>::Wait());
  EXPECT_EQ(good.sum_a.load(), 15);
}

TEST(EventSignalManagerTest, DeliversSigusr1AndIdempotentEnable) {
  auto r1 = sb::system::SignalManager::enable(sb::system::Signal::Enum::SIGUSR1);
  ASSERT_TRUE(r1.has_value()) << r1.error();
  auto r2 = sb::system::SignalManager::enable(sb::system::Signal::Enum::SIGUSR1);
  ASSERT_TRUE(r2.has_value());

  Usr1Receiver receiver;
  ASSERT_EQ(std::raise(static_cast<int>(sb::system::Signal::Enum::SIGUSR1)), 0);

  // Wait up to 2 seconds for bridge thread -> ThreadPool delivery
  for (int i = 0; i < 200 && receiver.count.load() == 0; ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  sb::event::Listener<sb::system::Signal::SIGUSR1>::Wait();

  EXPECT_EQ(receiver.count.load(), 1);
}

TEST(EventSignalManagerTest, EnableAllSkipsUncatchableSignals) {
  GTEST_FLAG_SET(death_test_style, "threadsafe");
  // Runs in a child process, so that the handlers do not outlive the test.
  EXPECT_EXIT(
      {
        const auto result = sb::system::SignalManager::enableAll();
        struct sigaction last = {};
        struct sigaction segv = {};
        ::sigaction(31, nullptr, &last);
        ::sigaction(11, nullptr, &segv);
        const bool ok = result.has_value() && last.sa_handler != SIG_DFL && segv.sa_handler != SIG_DFL &&
                        (segv.sa_flags & SA_RESETHAND) != 0;
        std::_Exit(ok ? 0 : 1);
      },
      ::testing::ExitedWithCode(0), "");
}

namespace {
struct SlowEvent {
  virtual void onSlow() = 0;
  void operator()() { onSlow(); }
};

std::atomic<int> slow_started{0};
std::atomic<int> slow_finished{0};

class SlowReceiver final : public sb::event::Listen<SlowEvent> {
 public:
  SlowReceiver() : Listen(this) {}
  ~SlowReceiver() { StopListening(); }

  void onSlow() override {
    ++slow_started;
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    if (state[0] == 'x') ++slow_finished;  // reads members, which must still be alive
  }

  std::string state = std::string(64, 'x');
};

struct OnceEvent {
  virtual void onOnce() = 0;
  void operator()() { onOnce(); }
};

class SelfRemoving final : public sb::event::Listen<OnceEvent> {
 public:
  SelfRemoving() : Listen(this) {}
  void onOnce() override {
    ++calls;
    StopListening();
  }
  int calls = 0;
};
}  // namespace

TEST(EventNotifierTest, DestructionWaitsForRunningAndDropsQueued) {
  {
    SlowReceiver receiver;
    for (int i = 0; i < 6; ++i) sb::event::Notify<SlowEvent>();
    while (slow_started == 0) std::this_thread::yield();
  }
  const int finished = slow_finished;
  EXPECT_EQ(finished, slow_started.load());
  sb::event::Listener<SlowEvent>::Wait();
  EXPECT_EQ(slow_finished.load(), finished);
  EXPECT_LT(finished, 6);
}

TEST(EventNotifierTest, ListenerCanRemoveItselfFromItsCallback) {
  SelfRemoving receiver;
  sb::event::NotifySync<OnceEvent>();
  sb::event::NotifySync<OnceEvent>();
  EXPECT_EQ(receiver.calls, 1);
}

TEST(EventSignalManagerTest, EnableBuildsManagerOutsideTheHandler) {
  GTEST_FLAG_SET(death_test_style, "threadsafe");
  EXPECT_EXIT(
      {
        const auto threads = [] {
          return std::distance(std::filesystem::directory_iterator("/proc/self/task"), {});
        };
        const auto before = threads();
        const auto result = sb::system::SignalManager::enable(sb::system::Signal::Enum::SIGUSR2);
        std::_Exit(result.has_value() && threads() > before ? 0 : 1);
      },
      ::testing::ExitedWithCode(0), "");
}

TEST(EventSignalManagerTest, SignalNamesStayUsableAsValues) {
  static_assert(SIGINT == static_cast<int>(sb::system::Signal::Enum::SIGINT));
  static_assert(SIGTERM == 15);
  EXPECT_NE(std::signal(SIGWINCH, SIG_IGN), SIG_ERR);
  std::signal(SIGWINCH, SIG_DFL);
}
