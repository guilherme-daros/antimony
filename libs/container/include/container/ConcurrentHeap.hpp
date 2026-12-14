#ifndef SB_CONTAINER_CONCURRENTHEAP_HPP
#define SB_CONTAINER_CONCURRENTHEAP_HPP

#include <mutex>
#include <optional>
#include <semaphore>
#include <thread>

#include "FibonacciHeap.hpp"
#include "RingBuffer.hpp"

namespace sb::container {

template <typename T, std::size_t HeapCapacity, std::size_t StagingCapacity>
class ConcurrentHeap {
  FibonacciHeap<T, HeapCapacity> heap_;
  RingBuffer<T, StagingCapacity> staging_;
  std::mutex consumer_mtx_;
  std::counting_semaphore<static_cast<std::ptrdiff_t>(HeapCapacity)> items_{0};
  // Free room across staging and heap together, so that draining can never overfill the heap.
  std::counting_semaphore<static_cast<std::ptrdiff_t>(HeapCapacity)> space_{static_cast<std::ptrdiff_t>(HeapCapacity)};

 public:
  // Blocks while HeapCapacity items are waiting to be popped.
  void push(const T& value) {
    space_.acquire();
    Room room{&space_};
    while (!staging_.try_push(value)) std::this_thread::yield();
    room.taken = nullptr;
    items_.release();
  }

  // Returns false if the heap or the staging buffer is full.
  bool try_push(const T& value) {
    if (!space_.try_acquire()) return false;
    Room room{&space_};
    if (!staging_.try_push(value)) return false;
    room.taken = nullptr;
    items_.release();
    return true;
  }

  T pop() {
    items_.acquire();
    return take();
  }

  std::optional<T> try_pop() {
    if (!items_.try_acquire()) return std::nullopt;
    return take();
  }

 private:
  // Gives the room back if the value does not get in, including when copying it throws.
  struct Room {
    std::counting_semaphore<static_cast<std::ptrdiff_t>(HeapCapacity)>* taken;
    ~Room() {
      if (taken != nullptr) taken->release();
    }
  };

  // The caller holds one permit of items_, so an item is in the heap or on its way through staging.
  T take() {
    std::lock_guard lk(consumer_mtx_);
    drain();
    // A producer that claimed an earlier staging cell and has not finished writing it hides the ones behind it.
    while (heap_.empty()) {
      std::this_thread::yield();
      drain();
    }
    T val = heap_.top();
    heap_.pop();
    space_.release();
    return val;
  }

  void drain() {
    T val;
    while (staging_.try_pop(val)) heap_.insert(val);
  }
};

}  // namespace sb::container

#endif  // SB_CONTAINER_CONCURRENTHEAP_HPP
