#ifndef SB_EVENT_DELIVERY_QUEUED_HPP
#define SB_EVENT_DELIVERY_QUEUED_HPP

// Callbacks run when the application calls poll().
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "Queue.hpp"

namespace sb::event::delivery {

template <typename Tag, typename Platform>
class QueuedDelivery {
  using Queue = delivery::Queue<Tag, Platform>;

 public:
  template <typename Task>
  static void post(Task&& task) {
    Queue::push(std::forward<Task>(task));
  }

  // Runs what was queued when it was called, and returns how many notifications that was. Does nothing while another
  // poll() is running, so callbacks never overlap.
  static auto poll() -> std::size_t {
    if (polling_.exchange(true)) {
      return 0;
    }
    poller_ = Platform::context_id();
    const std::uint64_t until = Queue::accepted();
    std::size_t count = 0;
    while (Queue::completed() < until && Queue::run_one()) {
      ++count;
    }
    poller_ = 0;
    polling_ = false;
    return count;
  }

  // Polls until what is queued now has run. False from inside a callback of this bus, which would wait for itself.
  static auto wait() -> bool {
    if (polling_ && poller_ == Platform::context_id()) {
      return false;
    }
    const std::uint64_t until = Queue::accepted();
    while (Queue::completed() < until) {
      if (poll() == 0) {
        Platform::yield();  // another context is polling
      }
    }
    return true;
  }

  static void start() {}

 private:
  static inline std::atomic<bool> polling_{false};
  static inline std::atomic<std::uintptr_t> poller_{0};
};

}  // namespace sb::event::delivery

#endif  // SB_EVENT_DELIVERY_QUEUED_HPP
