#include <gtest/gtest.h>
#include <atomic>
#include "sb_event.hpp"

namespace {
struct Ping {
  virtual void onPing(int v) = 0;
  void operator()(int v) { onPing(v); }
};

class Pong : public sb::event::Listen<Ping> {
 public:
  void onPing(int v) override { total.fetch_add(v, std::memory_order_relaxed); }
  std::atomic<int> total{0};
};
}  // namespace

TEST(AmalgSingleEvent, WorksStandalone) {
  sb::event::Listening<Pong> p;
  sb::event::NotifySync<Ping>(13);
  sb::event::Notify<Ping>(29);
  sb::event::Listener<Ping>::Wait();
  EXPECT_EQ(p.total.load(), 42);
}
