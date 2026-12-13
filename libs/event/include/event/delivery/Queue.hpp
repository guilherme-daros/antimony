#ifndef SB_EVENT_DELIVERY_QUEUE_HPP
#define SB_EVENT_DELIVERY_QUEUE_HPP

// Notifications waiting for their turn. Tag keeps the queue of one bus apart from the others.
#include <cstdint>
#include <deque>
#include <functional>
#include <utility>

#include "event/platform/Concept.hpp"

namespace sb::event::delivery {

template <typename Tag, typename Platform>
class Queue {
  using Lock = typename Platform::Lock;
  using Guard = platform::Guard<Lock>;

 public:
  template <typename Task>
  static void push(Task&& task) {
    const Guard guard{lock_};
    tasks_.emplace_back(std::forward<Task>(task));
    ++accepted_;
  }

  // Runs the oldest notification on the caller. False when there is none.
  static auto run_one() -> bool {
    std::function<void()> task;
    {
      const Guard guard{lock_};
      if (tasks_.empty()) {
        return false;
      }
      task = std::move(tasks_.front());
      tasks_.pop_front();
    }
    task();
    {
      const Guard guard{lock_};
      ++completed_;
    }
    done_.notify_all();
    return true;
  }

  static auto accepted() -> std::uint64_t {
    const Guard guard{lock_};
    return accepted_;
  }

  static auto completed() -> std::uint64_t {
    const Guard guard{lock_};
    return completed_;
  }

  // Blocks until the first `count` notifications have run on another context.
  static void wait_until(std::uint64_t count) {
    const Guard guard{lock_};
    done_.wait(lock_, [count] { return completed_ >= count; });
  }

 private:
  static inline Lock lock_;
  static inline typename Platform::Condition done_;
  static inline std::deque<std::function<void()>> tasks_;
  static inline std::uint64_t accepted_ = 0;
  static inline std::uint64_t completed_ = 0;
};

}  // namespace sb::event::delivery

#endif  // SB_EVENT_DELIVERY_QUEUE_HPP
