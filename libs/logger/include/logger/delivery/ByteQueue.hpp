#ifndef SB_LOGGER_DELIVERY_BYTE_QUEUE_HPP
#define SB_LOGGER_DELIVERY_BYTE_QUEUE_HPP

// A ring of length-prefixed records in fixed storage. It needs only the platform's lock, not compare-and-swap.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

#include "logger/platform/Concept.hpp"

namespace sb::logger::delivery {

template <std::size_t Capacity, typename Lock>
class ByteQueue {
 public:
  static constexpr std::size_t kHeader = sizeof(std::uint16_t);

  // Takes the whole record, or nothing when there is no room for it.
  auto try_push(std::string_view record) -> bool {
    const platform::Guard guard{lock_};
    if (record.size() + kHeader > Capacity - used_) {
      return false;
    }
    const auto length = static_cast<std::uint16_t>(record.size());
    copy_in(reinterpret_cast<const char*>(&length), kHeader);
    copy_in(record.data(), record.size());
    return true;
  }

  // Moves the oldest record into out, which must hold the largest record pushed. Returns its size, 0 when empty.
  auto pop(char* out) -> std::size_t {
    const platform::Guard guard{lock_};
    if (used_ == 0) {
      return 0;
    }
    std::uint16_t length = 0;
    copy_out(reinterpret_cast<char*>(&length), kHeader);
    copy_out(out, length);
    return length;
  }

  // Counts a record that could not be queued. Kept here so that it is guarded by the queue's own short lock.
  void count_drop() {
    const platform::Guard guard{lock_};
    ++dropped_;
  }

  auto dropped() -> std::size_t {
    const platform::Guard guard{lock_};
    return dropped_;
  }

 private:
  void copy_in(const char* from, std::size_t count) {
    const std::size_t tail = (head_ + used_) % Capacity;
    const std::size_t first = count < Capacity - tail ? count : Capacity - tail;
    std::memcpy(data_ + tail, from, first);
    std::memcpy(data_, from + first, count - first);
    used_ += count;
  }

  void copy_out(char* to, std::size_t count) {
    const std::size_t first = count < Capacity - head_ ? count : Capacity - head_;
    std::memcpy(to, data_ + head_, first);
    std::memcpy(to + first, data_, count - first);
    head_ = (head_ + count) % Capacity;
    used_ -= count;
  }

  Lock lock_;
  char data_[Capacity];
  std::size_t head_ = 0;
  std::size_t used_ = 0;
  std::size_t dropped_ = 0;
};

}  // namespace sb::logger::delivery

#endif  // SB_LOGGER_DELIVERY_BYTE_QUEUE_HPP
