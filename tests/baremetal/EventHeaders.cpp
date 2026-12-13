// sb::event built for a target without an operating system: listeners, queued notifications and poll().
#include <cstdint>
#include <string_view>

#include "event/Listen.hpp"

struct Board {
  struct Lock {
    void lock() {}
    void unlock() {}
  };
  static constexpr bool has_threads = false;
  static auto context_id() -> std::uintptr_t { return 0; }
};

struct Errors {
  template <typename Event>
  static void error(std::string_view) {}
};

using Irq = sb::event::Bus<Board, sb::event::Queued<8>, sb::event::MaxEvent<16>, sb::event::OnError<Errors>>;

struct Button {
  using Bus = Irq;
  virtual void onButton(int pin) = 0;
  void operator()(int pin) { onButton(pin); }
};

class Handler : public sb::event::Listen<Button> {
 public:
  void onButton(int pin) override {
    last = pin;
    StopListening();
  }
  int last = 0;
};

static_assert(sb::event::platform::Platform<Board>);

auto exercise() -> std::size_t {
  sb::event::Listening<Handler> handler;
  sb::event::Notify<Button>(3);
  sb::event::NotifySync<Button>(4);
  Irq::poll();
  Irq::wait();
  return Irq::dropped() + sb::event::listener_count<Button>() + static_cast<std::size_t>(handler.last);
}
