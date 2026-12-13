#ifndef SB_EVENT_DELIVERY_ASYNC_HPP
#define SB_EVENT_DELIVERY_ASYNC_HPP

// Callbacks run on the bus's own thread, one at a time and in the order they were notified.
#include <atomic>
#include <cstddef>
#include <cstdint>

#include "Queue.hpp"

namespace sb::event::delivery {

template <typename Tag, typename Platform, std::size_t Slots, std::size_t SlotSize, bool Block>
class AsyncDelivery {
  using Queue = delivery::Queue<Tag, Platform, Slots, SlotSize>;

 public:
  // A callback that notifies its own full bus drops and counts: the room it waits for is only made by returning.
  template <typename Task>
  static void post(Task& task) {
    auto& thread = worker();
    if (Block && worker_context_ != Platform::context_id()) {
      Queue::push(task);
    } else if (!Queue::try_push(task)) {
      Queue::count_drop();
      return;
    }
    thread.notify();
  }

  // Blocks until what is queued now has run. False from inside a callback of this bus, which would wait for itself.
  static auto wait() -> bool {
    if (worker_context_ == Platform::context_id()) {
      return false;
    }
    Queue::wait_until(Queue::accepted());
    return true;
  }

  static auto poll() -> std::size_t { return 0; }
  static auto dropped() -> std::size_t { return Queue::dropped(); }
  static void start() { worker(); }

 private:
  static auto drain_one() -> bool {
    worker_context_ = Platform::context_id();
    return Queue::run_one();
  }

  // Created on first use. Destroying it runs what is still queued.
  static auto worker() -> auto& {
    static typename Platform::Worker instance{&drain_one};
    return instance;
  }

  static inline std::atomic<std::uintptr_t> worker_context_{0};
};

}  // namespace sb::event::delivery

#endif  // SB_EVENT_DELIVERY_ASYNC_HPP
