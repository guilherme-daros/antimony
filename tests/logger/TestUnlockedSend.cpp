// Without threads the platform's lock may mask interrupts, so nothing may be sent while it is held. An interrupt that
// logs during a send is stood in for by a transport that logs from inside write().
#include <gtest/gtest.h>

#include <string>

#include "Frames.hpp"
#include "logger/Logger.hpp"

using namespace sb::logger;

namespace {

struct Irqless {
  static inline int held = 0;  // how many locks are taken: "interrupts are masked" while above 0
  struct Lock {
    void lock() { ++held; }
    void unlock() { --held; }
  };
  static constexpr bool has_threads = false;
  static auto context_id() -> std::uint32_t { return 0; }
  static auto now_ms() -> std::uint64_t { return 0; }
  static auto uptime_ms() -> std::uint64_t { return 0; }
};

// A port of its own for each Tag. interrupt, when set, runs once in the middle of the next write.
template <int Tag>
struct Port {
  static inline std::string bytes;
  static inline int locked_writes = 0;
  static inline void (*interrupt)() = nullptr;

  static void write(std::string_view out) {
    locked_writes += Irqless::held > 0 ? 1 : 0;
    bytes.append(out.substr(0, out.size() / 2));
    if (auto* handler = std::exchange(interrupt, nullptr)) handler();
    bytes.append(out.substr(out.size() / 2));
  }
  static void flush() {}
};

auto count(const std::string& text, std::string_view part) -> int {
  int found = 0;
  for (auto at = text.find(part); at != std::string::npos; at = text.find(part, at + 1)) ++found;
  return found;
}

}  // namespace

TEST(UnlockedSendTest, DirectDropsWhatInterruptsASend) {
  using P = Port<0>;
  using Out = Sink<Irqless, P>;
  using L = Logger<"direct", Out>;
  P::interrupt = [] { L::Info() << "from the interrupt"; };

  L::Info() << "from main";
  EXPECT_EQ(P::locked_writes, 0);
  EXPECT_EQ(count(P::bytes, "from main\n"), 1);
  EXPECT_EQ(count(P::bytes, "from the interrupt"), 0);
  EXPECT_EQ(Out::dropped(), 1U);

  L::Info() << "later";  // the transport is free again
  EXPECT_EQ(count(P::bytes, "later\n"), 1);
  EXPECT_EQ(Irqless::held, 0);
}

TEST(UnlockedSendTest, BufferedSendsWithoutTheLock) {
  using P = Port<1>;
  using Out = Sink<Irqless, P, Buffered<1>>;
  using L = Logger<"buffered", Out>;
  P::interrupt = [] { L::Info() << "from the interrupt"; };

  L::Info() << "from main";
  L::Info() << "later";

  EXPECT_EQ(P::locked_writes, 0);
  EXPECT_EQ(count(P::bytes, "from main\n"), 1);
  EXPECT_EQ(count(P::bytes, "from the interrupt"), 0);
  EXPECT_EQ(count(P::bytes, "later\n"), 1);
  EXPECT_EQ(Out::dropped(), 1U);
}

TEST(UnlockedSendTest, AsyncKeepsWhatInterruptsPoll) {
  using P = Port<2>;
  using Out = Sink<Irqless, P, Binary<>, Async<1024>>;
  using L = Logger<"async", Out>;
  P::interrupt = [] { L::Info() << 2; };

  L::Info() << 1;
  EXPECT_EQ(Out::poll(), 2U);

  EXPECT_EQ(P::locked_writes, 0);
  EXPECT_EQ(test::records_in(P::bytes).size(), 2U);  // both frames whole
  EXPECT_EQ(Out::dropped(), 0U);
}

TEST(UnlockedSendTest, DirectAndAsyncCanShareATransport) {
  using P = Port<3>;
  using Queued = Sink<Irqless, P, Binary<>, Async<1024>>;
  using Now = Sink<Irqless, P, Binary<>>;
  using Q = Logger<"queued", Queued>;
  using N = Logger<"now", Now>;
  P::interrupt = [] { N::Info() << 2; };

  Q::Info() << 1;
  Queued::poll();

  EXPECT_EQ(test::records_in(P::bytes).size(), 1U);  // not two frames mixed into each other
  EXPECT_EQ(Now::dropped(), 1U);
}

TEST(UnlockedSendTest, PollLeavesTheQueueWhileTheTransportIsBusy) {
  using P = Port<4>;
  using Queued = Sink<Irqless, P, Async<1024>>;
  using Now = Sink<Irqless, P>;
  using Q = Logger<"queued", Queued>;
  using N = Logger<"now", Now>;
  Q::Info() << "waiting";
  P::interrupt = [] { EXPECT_EQ(Queued::poll(), 0U); };

  N::Info() << "sending";

  EXPECT_EQ(Queued::poll(), 1U);
  EXPECT_EQ(count(P::bytes, "waiting\n"), 1);
}
