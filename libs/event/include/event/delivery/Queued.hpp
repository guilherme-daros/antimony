#ifndef SB_EVENT_DELIVERY_QUEUED_HPP
#define SB_EVENT_DELIVERY_QUEUED_HPP

// Callbacks run when the application calls poll(). A full queue drops and counts: waiting for room could wait for
// the very context that has to call poll().
#include <cstddef>
#include <cstdint>

#include "Queue.hpp"

namespace sb::event::delivery {

template <typename Tag, typename Platform, std::size_t Slots, std::size_t SlotSize>
class QueuedDelivery {
  using Queue = delivery::Queue<Tag, Platform, Slots, SlotSize>;
  using Guard = platform::Guard<typename Platform::Lock>;

 public:
  template <typename Task>
  static void post(Task& task) {
    if (!Queue::try_push(task)) {
      Queue::count_drop();
    }
  }

  // Runs what was queued when it was called, and returns how many notifications that was. Does nothing while another
  // poll() is running, so callbacks never overlap.
  static auto poll() -> std::size_t {
    {
      const Guard guard{lock_};
      if (polling_) {
        return 0;
      }
      polling_ = true;
      poller_ = Platform::context_id();
    }
    const std::uint64_t until = Queue::accepted();
    std::size_t count = 0;
    while (Queue::completed() < until && Queue::run_one()) {
      ++count;
    }
    const Guard guard{lock_};
    polling_ = false;
    return count;
  }

  // Polls until what is queued now has run. False from inside a callback of this bus, which would wait for itself.
  static auto wait() -> bool {
    const std::uint64_t until = Queue::accepted();
    while (Queue::completed() < until) {
      if (poll() > 0) {
        continue;
      }
      // Another poll() is running. It can only be waited for from another thread.
      if constexpr (Platform::has_threads) {
        if (polling_here()) {
          return false;
        }
        Platform::yield();
      } else {
        return Queue::completed() >= until;
      }
    }
    return true;
  }

  static auto dropped() -> std::size_t { return Queue::dropped(); }
  static void start() {}

 private:
  static auto polling_here() -> bool {
    const Guard guard{lock_};
    return polling_ && poller_ == Platform::context_id();
  }

  static inline typename Platform::Lock lock_;
  static inline bool polling_ = false;
  static inline std::uintptr_t poller_ = 0;
};

}  // namespace sb::event::delivery

#endif  // SB_EVENT_DELIVERY_QUEUED_HPP
