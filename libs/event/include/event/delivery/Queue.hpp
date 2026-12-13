#ifndef SB_EVENT_DELIVERY_QUEUE_HPP
#define SB_EVENT_DELIVERY_QUEUE_HPP

// A ring of notifications waiting for their turn, in fixed storage. Tag keeps the queue of one bus apart from the
// others. One context at a time takes notifications out; any may put them in.
#include <cstddef>
#include <cstdint>
#include <new>
#include <utility>

#include "event/platform/Concept.hpp"
#include "event/dispatch/Registry.hpp"

namespace sb::event::delivery {

template <typename Tag, typename Platform, std::size_t Slots, std::size_t SlotSize>
class Queue {
  using Lock = typename Platform::Lock;
  using Guard = platform::Guard<Lock>;

  // A notification of any type, and how to move it and run it.
  struct Slot {
    alignas(std::max_align_t) std::byte storage[SlotSize];
    void (*move)(void* to, void* from);
    void (*run)(void* task);
  };

 public:
  // False when the queue is full; the task is then left as it was.
  template <typename Task>
  static auto try_push(Task& task) -> bool {
    static_assert(sizeof(Task) <= SlotSize && alignof(Task) <= alignof(std::max_align_t),
                  "Queue: the notification does not fit in a slot");
    {
      const Guard guard{lock_};
      if (size_ == Slots) {
        return false;
      }
      Slot& slot = slots_[(head_ + size_) % Slots];
      ::new (static_cast<void*>(slot.storage)) Task(std::move(task));
      slot.move = [](void* to, void* from) {
        Task& source = *std::launder(static_cast<Task*>(from));
        ::new (to) Task(std::move(source));
        source.~Task();
      };
      slot.run = [](void* stored) {
        struct Destroy {
          Task& task;
          ~Destroy() { task.~Task(); }
        } destroy{*std::launder(static_cast<Task*>(stored))};
        destroy.task();
      };
      ++size_;
      ++accepted_;
    }
    return true;
  }

  // Puts the task in, waiting for room. Only on platforms with threads.
  template <typename Task>
  static void push(Task& task) {
    while (!try_push(task)) {
      const Guard guard{lock_};
      while (size_ == Slots) {
        changed_.wait(lock_);
      }
    }
  }

  // Runs the oldest notification on the caller. False when there is none.
  static auto run_one() -> bool {
    alignas(std::max_align_t) std::byte task[SlotSize];
    void (*run)(void*) = nullptr;
    {
      const Guard guard{lock_};
      if (size_ == 0) {
        return false;
      }
      Slot& slot = slots_[head_];
      slot.move(task, slot.storage);
      run = slot.run;
      head_ = (head_ + 1) % Slots;
      --size_;
    }
    signal();  // there is room again
    run(task);
    {
      const Guard guard{lock_};
      ++completed_;
    }
    signal();
    return true;
  }

  static void count_drop() {
    const Guard guard{lock_};
    ++dropped_;
  }

  static auto dropped() -> std::size_t {
    const Guard guard{lock_};
    return dropped_;
  }

  static auto accepted() -> std::uint64_t {
    const Guard guard{lock_};
    return accepted_;
  }

  static auto completed() -> std::uint64_t {
    const Guard guard{lock_};
    return completed_;
  }

  // Blocks until the first `count` notifications have run on another context. Only on platforms with threads.
  static void wait_until(std::uint64_t count) {
    const Guard guard{lock_};
    while (completed_ < count) {
      changed_.wait(lock_);
    }
  }

 private:
  static void signal() {
    if constexpr (Platform::has_threads) {
      changed_.notify_all();
    }
  }

  static inline Lock lock_;
  static inline typename dispatch::detail::ConditionFor<Platform>::type changed_;
  static inline Slot slots_[Slots];
  static inline std::size_t head_ = 0;
  static inline std::size_t size_ = 0;
  static inline std::size_t dropped_ = 0;
  static inline std::uint64_t accepted_ = 0;
  static inline std::uint64_t completed_ = 0;
};

}  // namespace sb::event::delivery

#endif  // SB_EVENT_DELIVERY_QUEUE_HPP
