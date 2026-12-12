#ifndef SB_LOGGER_DELIVERY_BUFFERED_HPP
#define SB_LOGGER_DELIVERY_BUFFERED_HPP

// Collects records and writes them once Size bytes are waiting.
#include <cstddef>
#include <cstring>
#include <string_view>

#include "logger/platform/Concept.hpp"

namespace sb::logger::delivery {

template <typename Link, std::size_t Size, std::size_t MaxRecord>
class Buffered {
 public:
  static void deliver(std::string_view record) {
    if constexpr (Link::Platform::has_threads) {
      flush_at_exit();
    }
    const platform::Guard guard{Link::lock};
    Link::frame(record, [](std::string_view bytes) {
      std::memcpy(buffer_ + used_, bytes.data(), bytes.size());  // fits: used_ < Size on entry
      used_ += bytes.size();
    });
    if (used_ >= Size) {
      write_buffer();
    }
  }

  static void flush() {
    const platform::Guard guard{Link::lock};
    write_buffer();
  }

  static auto poll() -> std::size_t { return 0; }
  static auto dropped() -> std::size_t { return 0; }

 private:
  static void write_buffer() {
    if (used_ > 0) {
      Link::transport.write({buffer_, used_});
      used_ = 0;
    }
    Link::transport.flush();
  }

  // Writes out what is still buffered when the program exits normally (not on abort or an unhandled signal).
  // Created on first use, after the transport was opened, so it is destroyed before the transport is.
  static void flush_at_exit() {
    static const struct Flusher {
      ~Flusher() { flush(); }
    } flusher;
  }

  static inline char buffer_[Size + Link::max_output(MaxRecord)];
  static inline std::size_t used_ = 0;
};

}  // namespace sb::logger::delivery

#endif  // SB_LOGGER_DELIVERY_BUFFERED_HPP
