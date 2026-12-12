#ifndef SB_LOGGER_DELIVERY_BUFFERED_HPP
#define SB_LOGGER_DELIVERY_BUFFERED_HPP

// Collects records and writes them once Size bytes are waiting.
#include <cstddef>
#include <mutex>
#include <ostream>
#include <string>
#include <string_view>

namespace sb::logger::delivery {

template <auto& Transport, std::size_t Size>
class Buffered {
 public:
  static void deliver(std::string_view record) {
    flush_at_exit();
    std::scoped_lock lock{Transport.mutex()};
    buffer_.append(record);
    if (buffer_.size() >= Size) {
      write_buffer();
    }
  }

  static void flush() {
    std::scoped_lock lock{Transport.mutex()};
    write_buffer();
  }

 private:
  static void write_buffer() {
    Transport.stream() << buffer_ << std::flush;
    buffer_.clear();
  }

  // Writes out what is still buffered when the program exits normally (not on abort or an unhandled signal).
  // Created on first use, after the output stream, so it is destroyed before the stream is.
  static void flush_at_exit() {
    Transport.stream();
    static const struct Flusher {
      ~Flusher() { flush(); }
    } flusher;
  }

  static inline std::string buffer_;
};

}  // namespace sb::logger::delivery

#endif  // SB_LOGGER_DELIVERY_BUFFERED_HPP
