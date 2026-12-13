// Events on a microcontroller: notified from an interrupt, handled from the main loop. The board support is the one
// of the logger's example. Returns 0, which ends the emulator successfully, only if everything arrived as expected.
#include <cstdint>
#include <string_view>

#include "Board.hpp"
#include "event/Listen.hpp"

namespace {

struct Errors {
  template <typename Event>
  static void error(std::string_view) {}
};

// Board is also a platform for sb::event: a lock, a context id and no threads.
using Interrupts = sb::event::Bus<Board, sb::event::Queued<4>, sb::event::MaxEvent<8>, sb::event::OnError<Errors>>;

struct Tick {
  using Bus = Interrupts;
  virtual void onTick(std::uint32_t at) = 0;
  void operator()(std::uint32_t at) { onTick(at); }
};

struct Burst {
  using Bus = Interrupts;
  virtual void onBurst(int n) = 0;
  void operator()(int n) { onBurst(n); }
};

class Counter : public sb::event::Listen<Tick, Burst> {
 public:
  void onTick(std::uint32_t at) override {
    ++ticks;
    last = at;
    in_interrupt |= Board::context_id() != 0;
  }
  void onBurst(int n) override { sum += n; }

  std::uint32_t ticks = 0;
  std::uint32_t last = 0;
  int sum = 0;
  bool in_interrupt = false;
};

}  // namespace

extern "C" void TIMER0_IRQHandler() {
  Timer::acknowledge();
  uptime = uptime + 1;
  if (uptime <= 3) {
    sb::event::Notify<Tick>(static_cast<std::uint32_t>(uptime));
  }
  if (uptime == 10) {
    for (int n = 1; n <= 6; ++n) sb::event::Notify<Burst>(n);  // two more than the queue holds
  }
}

int main() {
  sb::event::Listening<Counter> counter;
  Timer::start();

  while (uptime < 12) {
    Interrupts::poll();
  }
  Interrupts::wait();

  const bool ticked = counter.ticks == 3 && counter.last == 3 && !counter.in_interrupt;
  const bool burst = counter.sum == 1 + 2 + 3 + 4 && Interrupts::dropped() == 2;
  return ticked && burst && sb::event::listener_count<Tick>() == 1 ? 0 : 1;
}
