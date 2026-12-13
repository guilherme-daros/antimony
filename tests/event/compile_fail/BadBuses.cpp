// Each definition below must be rejected. tests/CMakeLists.txt compiles this file once for each.
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "event/Notifier.hpp"

struct Text {
  virtual void onText(std::string_view text) = 0;
  void operator()(std::string_view text) { onText(text); }
};

struct Counter {
  virtual void onCounter(int& count) = 0;
  void operator()(int& count) { onCounter(count); }
};

struct Big {
  virtual void onBig(const std::array<char, 100>& big) = 0;
  void operator()(const std::array<char, 100>& big) { onBig(big); }
};

struct Board {
  struct Lock {
    void lock() {}
    void unlock() {}
  };
  static constexpr bool has_threads = false;
  static auto context_id() -> std::uintptr_t { return 0; }
};

void bad() {
#if defined(VIEW)
  sb::event::Notify<Text>(std::string_view{"x"});
#elif defined(REFERENCE)
  int count = 0;
  sb::event::Notify<Counter>(count);
#elif defined(UNKNOWN_OPTION)
  sb::event::Bus<int>::wait();
#elif defined(TWO_DELIVERIES)
  sb::event::Bus<sb::event::Direct, sb::event::Queued<4>>::wait();
#elif defined(EMPTY_QUEUE)
  sb::event::Bus<sb::event::Queued<0>>::wait();
#elif defined(TOO_BIG)
  sb::event::Notify<Big>(std::array<char, 100>{});
#elif defined(ASYNC_WITHOUT_THREADS)
  sb::event::Bus<Board, sb::event::Async<4>>::wait();
#endif
}
