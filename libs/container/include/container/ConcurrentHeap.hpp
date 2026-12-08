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
  std::counting_semaphore<static_cast<std::ptrdiff_t>(HeapCapacity)> sem_{0};

 public:
  void push(const T& value) {
    while (!staging_.try_push(value)) std::this_thread::yield();
    sem_.release();
  }

  bool try_push(const T& value) {
    if (!staging_.try_push(value)) return false;
    sem_.release();
    return true;
  }

  T pop() {
    sem_.acquire();
    std::lock_guard lk(consumer_mtx_);
    drain();
    T val = heap_.top();
    heap_.pop();
    return val;
  }

  std::optional<T> try_pop() {
    if (!sem_.try_acquire()) return std::nullopt;
    std::lock_guard lk(consumer_mtx_);
    drain();
    T val = heap_.top();
    heap_.pop();
    return val;
  }

 private:
  void drain() {
    T val;
    while (staging_.try_pop(val)) heap_.insert(val);
  }
};

}  // namespace sb::container

#endif  // SB_CONTAINER_CONCURRENTHEAP_HPP
