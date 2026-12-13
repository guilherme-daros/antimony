#ifndef SB_EVENT_DELIVERY_DIRECT_HPP
#define SB_EVENT_DELIVERY_DIRECT_HPP

// Callbacks run at once, on the context that notifies.
#include <cstddef>

namespace sb::event::delivery {

struct DirectDelivery {
  template <typename Task>
  static void post(Task& task) {
    task();
  }
  static auto wait() -> bool { return true; }
  static auto poll() -> std::size_t { return 0; }
  static auto dropped() -> std::size_t { return 0; }
  static void start() {}
};

}  // namespace sb::event::delivery

#endif  // SB_EVENT_DELIVERY_DIRECT_HPP
