#ifndef SB_CONTAINER_RINGBUFFER_HPP
#define SB_CONTAINER_RINGBUFFER_HPP

#include <atomic>
#include <cstddef>
#include <memory>
#include <new>
#include <type_traits>

namespace sb::container {

template <typename T, std::size_t Capacity>
class RingBuffer {
  static_assert(Capacity > 0 && (Capacity & (Capacity - 1)) == 0, "Capacity must be a power of 2");

 public:
  RingBuffer() {
    for (std::size_t i = 0; i < Capacity; ++i) buffer_[i].sequence.store(i, std::memory_order_relaxed);
  }

  ~RingBuffer() {
    T tmp;
    while (try_pop(tmp)) {
    }
  }

  RingBuffer(const RingBuffer&) = delete;
  RingBuffer& operator=(const RingBuffer&) = delete;

  bool try_push(const T& value) {
    std::size_t pos = enqueue_pos_.load(std::memory_order_relaxed);
    for (;;) {
      Cell& cell = buffer_[pos & kMask];
      std::size_t seq = cell.sequence.load(std::memory_order_acquire);
      auto diff = static_cast<std::ptrdiff_t>(seq) - static_cast<std::ptrdiff_t>(pos);
      if (diff == 0) {
        if (enqueue_pos_.compare_exchange_weak(pos, pos + 1, std::memory_order_relaxed)) {
          std::construct_at(cell.ptr(), value);
          cell.sequence.store(pos + 1, std::memory_order_release);
          return true;
        }
      } else if (diff < 0) {
        return false;
      } else {
        pos = enqueue_pos_.load(std::memory_order_relaxed);
      }
    }
  }

  bool try_pop(T& result) {
    std::size_t pos = dequeue_pos_.load(std::memory_order_relaxed);
    for (;;) {
      Cell& cell = buffer_[pos & kMask];
      std::size_t seq = cell.sequence.load(std::memory_order_acquire);
      auto diff = static_cast<std::ptrdiff_t>(seq) - static_cast<std::ptrdiff_t>(pos + 1);
      if (diff == 0) {
        if (dequeue_pos_.compare_exchange_weak(pos, pos + 1, std::memory_order_relaxed)) {
          result = std::move(*cell.ptr());
          if constexpr (!std::is_trivially_destructible_v<T>) std::destroy_at(cell.ptr());
          cell.sequence.store(pos + Capacity, std::memory_order_release);
          return true;
        }
      } else if (diff < 0) {
        return false;
      } else {
        pos = dequeue_pos_.load(std::memory_order_relaxed);
      }
    }
  }

 private:
  static constexpr std::size_t kMask = Capacity - 1;

  struct Cell {
    std::atomic<std::size_t> sequence;
    alignas(T) std::byte storage[sizeof(T)];

    T* ptr() { return std::launder(reinterpret_cast<T*>(storage)); }
  };

  Cell buffer_[Capacity];
  char pad0_[64 - sizeof(Cell) % 64]{};
  alignas(64) std::atomic<std::size_t> enqueue_pos_{0};
  alignas(64) std::atomic<std::size_t> dequeue_pos_{0};
};

}  // namespace sb::container

#endif  // SB_CONTAINER_RINGBUFFER_HPP
