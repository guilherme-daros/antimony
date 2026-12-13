#include <filesystem>
#include <iterator>
#include <string>
#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <csignal>
#include <memory>
#include <string_view>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <vector>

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

class SyncReceiver : public sb::event::Listen<TestEventA, TestEventB> {
 public:
  void onTestEventA(int x) override { sum_a.fetch_add(x, std::memory_order_relaxed); }
  void onTestEventB(int a, int b) override { sum_b.fetch_add(a + b, std::memory_order_relaxed); }

  std::atomic<int> sum_a{0};
  std::atomic<int> sum_b{0};
};

class ThrowingReceiver : public sb::event::Listen<TestEventA> {
 public:
  void onTestEventA(int) override { throw std::runtime_error("intentional listener failure"); }
};

class Usr1Receiver : public sb::event::Listen<sb::system::Signal::SIGUSR1> {
 public:
  void onSIGUSR1() override { count.fetch_add(1, std::memory_order_relaxed); }

  std::atomic<int> count{0};
};

}  // namespace

TEST(EventNotifierTest, SyncAsyncMultipleEventsAndRaiiUnregister) {
  {
    sb::event::Listening<SyncReceiver> r1;
    sb::event::Listening<SyncReceiver> r2;

    sb::event::NotifySync<TestEventA>(10);
    EXPECT_EQ(r1.sum_a.load(), 10);
    EXPECT_EQ(r2.sum_a.load(), 10);

    sb::event::Notify<TestEventA>(5);
    sb::event::Notify<TestEventB>(3, 4);
    sb::event::DefaultBus::wait();
    sb::event::DefaultBus::wait();

    EXPECT_EQ(r1.sum_a.load(), 15);
    EXPECT_EQ(r2.sum_a.load(), 15);
    EXPECT_EQ(r1.sum_b.load(), 7);
    EXPECT_EQ(r2.sum_b.load(), 7);
  }

  // Both receivers destroyed -> notify list should be empty and safe to notify
  EXPECT_EQ(sb::event::listener_count<TestEventA>(), 0U);
  EXPECT_EQ(sb::event::listener_count<TestEventB>(), 0U);
  sb::event::NotifySync<TestEventA>(99);
}

TEST(EventNotifierTest, ExceptionInOneListenerDoesNotBreakOthers) {
  sb::event::Listening<ThrowingReceiver> bad;
  sb::event::Listening<SyncReceiver> good;

  EXPECT_NO_THROW(sb::event::NotifySync<TestEventA>(7));
  EXPECT_EQ(good.sum_a.load(), 7);

  EXPECT_NO_THROW(sb::event::Notify<TestEventA>(8));
  EXPECT_NO_THROW(sb::event::DefaultBus::wait());
  EXPECT_EQ(good.sum_a.load(), 15);
}

TEST(EventSignalManagerTest, DeliversSigusr1AndIdempotentEnable) {
  auto r1 = sb::system::SignalManager::enable(sb::system::Signal::Enum::SIGUSR1);
  ASSERT_TRUE(r1.has_value()) << r1.error();
  auto r2 = sb::system::SignalManager::enable(sb::system::Signal::Enum::SIGUSR1);
  ASSERT_TRUE(r2.has_value());

  sb::event::Listening<Usr1Receiver> receiver;
  ASSERT_EQ(std::raise(static_cast<int>(sb::system::Signal::Enum::SIGUSR1)), 0);

  // Wait up to 2 seconds for bridge thread -> ThreadPool delivery
  for (int i = 0; i < 200 && receiver.count.load() == 0; ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  sb::system::SignalBus::wait();

  EXPECT_EQ(receiver.count.load(), 1);
}

TEST(EventSignalManagerTest, CrashSignalIsHandledOnce) {
  GTEST_FLAG_SET(death_test_style, "threadsafe");
  // Runs in a child process, so that the handler does not outlive the test.
  EXPECT_EXIT(
      {
        const auto result = sb::system::SignalManager::enable(sb::system::Signal::Enum::SIGSEGV);
        struct sigaction segv = {};
        ::sigaction(SIGSEGV, nullptr, &segv);
        const bool ok = result.has_value() && segv.sa_handler != SIG_DFL && (segv.sa_flags & SA_RESETHAND) != 0;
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

class SlowReceiver : public sb::event::Listen<SlowEvent> {
 public:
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

class SelfRemoving : public sb::event::Listen<OnceEvent> {
 public:
  void onOnce() override {
    ++calls;
    StopListening();
  }
  int calls = 0;
};
}  // namespace

TEST(EventNotifierTest, DestructionWaitsForRunningAndDropsQueued) {
  {
    sb::event::Listening<SlowReceiver> receiver;
    for (int i = 0; i < 6; ++i) sb::event::Notify<SlowEvent>();
    while (slow_started == 0) std::this_thread::yield();
  }
  const int finished = slow_finished;
  EXPECT_EQ(finished, slow_started.load());
  sb::event::DefaultBus::wait();
  EXPECT_EQ(slow_finished.load(), finished);
  EXPECT_LT(finished, 6);
}

TEST(EventNotifierTest, ListenerCanRemoveItselfFromItsCallback) {
  sb::event::Listening<SelfRemoving> receiver;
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

namespace {
struct CtorEvent {
  virtual void onCtorEvent() = 0;
  void operator()() { onCtorEvent(); }
};

class CtorNotifier : public sb::event::Listen<CtorEvent> {
 public:
  explicit CtorNotifier(int start) : calls(start) { sb::event::NotifySync<CtorEvent>(); }
  void onCtorEvent() override { ++calls; }
  int calls;
};

struct LingerEvent {
  virtual void onLinger() = 0;
  void operator()() { onLinger(); }
};

std::atomic<bool> linger_removed{false};
std::atomic<bool> linger_done{false};

class Lingering : public sb::event::Listen<LingerEvent> {
 public:
  void onLinger() override {
    StopListening();
    linger_removed = true;
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    linger_done = true;
  }
};
}  // namespace

TEST(EventNotifierTest, ListensOnlyOnceFullyConstructed) {
  static_assert(std::is_abstract_v<CtorNotifier>);
  static_assert(!std::is_copy_constructible_v<sb::event::Listening<CtorNotifier>>);
  static_assert(!std::is_move_constructible_v<sb::event::Listening<CtorNotifier>>);

  sb::event::Listening<CtorNotifier> receiver(10);
  EXPECT_EQ(receiver.calls, 10);
  sb::event::NotifySync<CtorEvent>();
  EXPECT_EQ(receiver.calls, 11);
}

TEST(EventNotifierTest, DestructionWaitsForCallbackThatRemovedItself) {
  {
    sb::event::Listening<Lingering> receiver;
    sb::event::Notify<LingerEvent>();
    while (!linger_removed) std::this_thread::yield();
  }
  EXPECT_TRUE(linger_done.load());
  sb::event::DefaultBus::wait();
}

namespace {
struct LateEvent {
  virtual void onLate() = 0;
  void operator()() { onLate(); }
};

std::atomic<bool> late_release{false};

class Blocker : public sb::event::Listen<LateEvent> {
 public:
  void onLate() override {
    while (!late_release) std::this_thread::yield();
    ++calls;
  }
  std::atomic<int> calls{0};
};
}  // namespace

TEST(EventNotifierTest, QueuedNotificationSkipsListenersThatRegisterLater) {
  sb::event::Listening<Blocker> first;
  sb::event::Notify<LateEvent>();
  sb::event::Listening<Blocker> second;
  late_release = true;
  first.Wait();
  EXPECT_EQ(first.calls.load(), 1);
  EXPECT_EQ(second.calls.load(), 0);
}

namespace {
struct Records {
  template <typename Event>
  static void error(std::string_view what) {
    last = what;
    ++count;
  }
  static inline std::string last;
  static inline std::atomic<int> count{0};
};

using Ordered = sb::event::Bus<sb::event::Name<"ordered">, sb::event::OnError<Records>>;
using Other = sb::event::Bus<sb::event::Name<"other">>;
using Polled = sb::event::Bus<sb::event::Queued<8>>;
using Inline = sb::event::Bus<sb::event::Direct>;

struct Step {
  using Bus = Ordered;
  virtual void onStep(int n) = 0;
  void operator()(int n) { onStep(n); }
};
struct Stuck {
  using Bus = Other;
  virtual void onStuck() = 0;
  void operator()() { onStuck(); }
};
struct Tick {
  using Bus = Polled;
  virtual void onTick(int n) = 0;
  void operator()(int n) { onTick(n); }
};
struct Now {
  using Bus = Inline;
  virtual void onNow(int& out) = 0;
  void operator()(int& out) { onNow(out); }
};
struct Muted {
  using Bus = sb::event::NullBus;
  virtual void onMuted() = 0;
  void operator()() { onMuted(); }
};

class Sequence : public sb::event::Listen<Step> {
 public:
  void onStep(int n) override {
    if (++active != 1 || n != next++) ordered = false;
    if (n == 500) waited_inside = Wait() ? 1 : 0;
    if (n == 999) {
      --active;
      throw std::runtime_error("boom");
    }
    --active;
  }
  std::atomic<int> active{0};
  int next = 0;
  int waited_inside = -1;
  bool ordered = true;
};

std::atomic<bool> unstick{false};
class StuckListener : public sb::event::Listen<Stuck> {
 public:
  void onStuck() override {
    while (!unstick) std::this_thread::yield();
  }
};

class Ticker : public sb::event::Listen<Tick> {
 public:
  void onTick(int n) override { sum += n; }
  int sum = 0;
};

class Writer : public sb::event::Listen<Now> {
 public:
  void onNow(int& out) override { out = 42; }
};

class Silent : public sb::event::Listen<Muted> {
 public:
  void onMuted() override { ++calls; }
  int calls = 0;
};

struct Left {
  using Bus = Ordered;
  virtual void onLeft() = 0;
  void operator()() { onLeft(); }
};
struct Right {
  using Bus = Ordered;
  virtual void onRight() = 0;
  void operator()() { onRight(); }
};
struct OnLeft : sb::event::Listen<Left> {
  void onLeft() override;
};
struct OnRight : sb::event::Listen<Right> {
  void onRight() override;
};
// After the classes: Listening<T> derives from T, so T has to be complete.
std::unique_ptr<sb::event::Listening<OnLeft>> left;
std::unique_ptr<sb::event::Listening<OnRight>> right;
void OnLeft::onLeft() { right.reset(); }
void OnRight::onRight() { left.reset(); }
}  // namespace

TEST(EventBusTest, OneBusRunsCallbacksOneAtATimeAndInOrder) {
  sb::event::Listening<Sequence> sequence;
  for (int i = 0; i < 1000; ++i) sb::event::Notify<Step>(i);
  EXPECT_TRUE(sequence.Wait());
  EXPECT_TRUE(sequence.ordered);
  EXPECT_EQ(sequence.next, 1000);
  EXPECT_EQ(sequence.waited_inside, 0);
  EXPECT_EQ(Records::last, "boom");
  EXPECT_EQ(Records::count.load(), 1);
}

TEST(EventBusTest, AStuckBusDoesNotHoldUpAnother) {
  sb::event::Listening<StuckListener> stuck;
  sb::event::Listening<Sequence> sequence;
  sb::event::Notify<Stuck>();
  sb::event::Notify<Step>(0);
  EXPECT_TRUE(Ordered::wait());
  EXPECT_EQ(sequence.next, 1);
  unstick = true;
  Other::wait();
}

TEST(EventBusTest, ListenersOfOneBusCanDestroyEachOther) {
  left = std::make_unique<sb::event::Listening<OnLeft>>();
  right = std::make_unique<sb::event::Listening<OnRight>>();
  sb::event::Notify<Left>();
  sb::event::Notify<Right>();
  EXPECT_TRUE(Ordered::wait());
  EXPECT_EQ(right, nullptr);
  left.reset();
}

TEST(EventBusTest, QueuedRunsOnPoll) {
  sb::event::Listening<Ticker> ticker;
  sb::event::Notify<Tick>(1);
  sb::event::Notify<Tick>(2);
  EXPECT_EQ(ticker.sum, 0);
  EXPECT_EQ(Polled::poll(), 2U);
  EXPECT_EQ(ticker.sum, 3);
}

TEST(EventBusTest, DirectAndSyncPassReferences) {
  sb::event::Listening<Writer> writer;
  int value = 0;
  sb::event::NotifySync<Now>(value);
  EXPECT_EQ(value, 42);
}

TEST(EventBusTest, NullBusDeliversNothing) {
  sb::event::Listening<Silent> silent;
  sb::event::Notify<Muted>();
  sb::event::NotifySync<Muted>();
  EXPECT_EQ(silent.calls, 0);
}

namespace {
using Small = sb::event::Bus<sb::event::Name<"small">, sb::event::Async<4>>;
using Lossy = sb::event::Bus<sb::event::Name<"lossy">, sb::event::Async<4, sb::event::Overflow::Drop>>;
using Few = sb::event::Bus<sb::event::Name<"few">, sb::event::Queued<4>>;

template <typename BusT>
struct Load {
  using Bus = BusT;
  virtual void onLoad(int n) = 0;
  void operator()(int n) { onLoad(n); }
};

std::atomic<bool> gate{false};

template <typename BusT>
class Gated : public sb::event::Listen<Load<BusT>> {
 public:
  void onLoad(int) override {
    while (!gate) std::this_thread::yield();
    ++calls;
  }
  std::atomic<int> calls{0};
};

class Flooder : public sb::event::Listen<Load<Small>> {
 public:
  void onLoad(int n) override {
    ++calls;
    if (n == 0) {
      for (int i = 1; i <= 10; ++i) sb::event::Notify<Load<Small>>(i);
    }
  }
  std::atomic<int> calls{0};
};

struct Removal {
  virtual void onRemoval() = 0;
  void operator()() { onRemoval(); }
};
struct Victim;
struct Remover : sb::event::Listen<Removal> {
  void onRemoval() override;
};
struct Victim : sb::event::Listen<Removal> {
  void onRemoval() override { ++calls; }
  int calls = 0;
};
std::unique_ptr<sb::event::Listening<Victim>> victim;
void Remover::onRemoval() { victim.reset(); }
}  // namespace

TEST(EventQueueTest, QueuedDropsAndCountsWhenFull) {
  gate = true;
  sb::event::Listening<Gated<Few>> listener;
  const std::size_t before = Few::dropped();
  for (int i = 0; i < 10; ++i) sb::event::Notify<Load<Few>>(i);
  EXPECT_EQ(Few::dropped() - before, 6U);
  EXPECT_EQ(Few::poll(), 4U);
  EXPECT_EQ(listener.calls.load(), 4);
}

TEST(EventQueueTest, AsyncBlocksTheSenderWhenFull) {
  gate = false;
  sb::event::Listening<Gated<Small>> listener;
  std::atomic<int> sent{0};
  std::thread sender([&] {
    for (int i = 0; i < 20; ++i) {
      sb::event::Notify<Load<Small>>(i);
      ++sent;
    }
  });
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  EXPECT_LE(sent.load(), 5);  // one running and four queued
  gate = true;
  sender.join();
  EXPECT_TRUE(Small::wait());
  EXPECT_EQ(listener.calls.load(), 20);
  EXPECT_EQ(Small::dropped(), 0U);
}

TEST(EventQueueTest, AsyncCanDropInstead) {
  gate = false;
  sb::event::Listening<Gated<Lossy>> listener;
  for (int i = 0; i < 20; ++i) sb::event::Notify<Load<Lossy>>(i);
  EXPECT_GE(Lossy::dropped(), 15U);
  gate = true;
  Lossy::wait();
  EXPECT_EQ(listener.calls.load() + static_cast<int>(Lossy::dropped()), 20);
}

TEST(EventQueueTest, CallbackNotifyingItsOwnFullBusDoesNotDeadlock) {
  sb::event::Listening<Flooder> flooder;
  const std::size_t before = Small::dropped();
  sb::event::Notify<Load<Small>>(0);
  while (flooder.calls < 5) std::this_thread::yield();
  Small::wait();
  EXPECT_EQ(Small::dropped() - before, 6U);
}

TEST(EventRegistryTest, ACallbackMayDestroyTheNextListener) {
  sb::event::Listening<Remover> remover;
  victim = std::make_unique<sb::event::Listening<Victim>>();
  sb::event::Listening<Victim> last;
  sb::event::NotifySync<Removal>();
  EXPECT_EQ(victim, nullptr);
  EXPECT_EQ(last.calls, 1);
}

TEST(EventSignalManagerTest, ASlowEventDoesNotDelaySignals) {
  ASSERT_TRUE(sb::system::SignalManager::enable(sb::system::Signal::Enum::SIGUSR1).has_value());
  sb::event::Listening<Usr1Receiver> receiver;
  gate = false;
  sb::event::Listening<Gated<Lossy>> slow;  // holds up its own bus until the gate opens
  sb::event::Notify<Load<Lossy>>(0);

  ASSERT_EQ(std::raise(SIGUSR1), 0);
  for (int i = 0; i < 200 && receiver.count.load() == 0; ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  EXPECT_EQ(receiver.count.load(), 1);
  gate = true;
  Lossy::wait();
}

TEST(EventSignalManagerTest, EverySignalIsDeliveredOrCountedAsDropped) {
  ASSERT_TRUE(sb::system::SignalManager::enable(sb::system::Signal::Enum::SIGUSR1).has_value());
  sb::event::Listening<Usr1Receiver> receiver;
  const std::size_t dropped_before = sb::system::SignalManager::dropped();
  constexpr std::size_t kRaised = 100000;
  for (std::size_t i = 0; i < kRaised; ++i) std::raise(SIGUSR1);

  const auto accounted = [&] {
    return static_cast<std::size_t>(receiver.count.load()) + sb::system::SignalManager::dropped() - dropped_before;
  };
  for (int i = 0; i < 1000 && accounted() < kRaised; ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  EXPECT_EQ(accounted(), kRaised);
}

TEST(EventSignalManagerTest, EnableFromSeveralThreads) {
  GTEST_FLAG_SET(death_test_style, "threadsafe");
  EXPECT_EXIT(
      {
        std::vector<std::thread> threads;
        std::atomic<bool> ok{true};
        for (const auto s : {sb::system::Signal::Enum::SIGUSR1, sb::system::Signal::Enum::SIGUSR2,
                             sb::system::Signal::Enum::SIGHUP, sb::system::Signal::Enum::SIGWINCH}) {
          threads.emplace_back([s, &ok] {
            if (!sb::system::SignalManager::enable(s)) ok = false;
          });
        }
        for (auto& thread : threads) thread.join();
        std::_Exit(ok ? 0 : 1);
      },
      ::testing::ExitedWithCode(0), "");
}
