// Each definition below must be rejected. tests/CMakeLists.txt compiles this file once for each.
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
#endif
}
