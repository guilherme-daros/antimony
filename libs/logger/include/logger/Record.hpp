#ifndef SB_LOGGER_RECORD_HPP
#define SB_LOGGER_RECORD_HPP

// The bytes of one record, in storage of a fixed size. Nothing here allocates.
#include <cstddef>
#include <cstring>
#include <string_view>

namespace sb::logger {

class RecordBuffer {
 public:
  RecordBuffer(char* data, std::size_t capacity) : data_(data), capacity_(capacity) {}
  RecordBuffer(const RecordBuffer&) = delete;
  auto operator=(const RecordBuffer&) -> RecordBuffer& = delete;

  // Copies as much as fits, and remembers that something did not.
  void append(std::string_view bytes) {
    const std::size_t count = bytes.size() < room() ? bytes.size() : room();
    if (count > 0) {
      std::memcpy(data_ + size_, bytes.data(), count);
    }
    size_ += count;
    truncated_ = truncated_ || count < bytes.size();
  }

  void append(char c) { append(std::string_view{&c, 1}); }

  auto data() -> char* { return data_; }
  auto view() const -> std::string_view { return {data_, size_}; }
  auto size() const -> std::size_t { return size_; }
  auto room() const -> std::size_t { return capacity_ - size_; }
  auto truncated() const -> bool { return truncated_; }
  void mark_truncated() { truncated_ = true; }

  // Replaces the end of a full buffer, for a marker that has to be there.
  void overwrite_end(std::string_view tail) {
    if (tail.size() > capacity_) {
      return;
    }
    if (tail.size() > room()) {
      size_ = capacity_ - tail.size();
    }
    std::memcpy(data_ + size_, tail.data(), tail.size());
    size_ += tail.size();
  }

 private:
  char* data_;
  std::size_t capacity_;
  std::size_t size_ = 0;
  bool truncated_ = false;
};

template <std::size_t Capacity>
class Record : public RecordBuffer {
 public:
  Record() : RecordBuffer(storage_, Capacity) {}

 private:
  char storage_[Capacity];
};

}  // namespace sb::logger

#endif  // SB_LOGGER_RECORD_HPP
