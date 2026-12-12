#ifndef SB_LOGGER_DELIVERY_ASYNC_HPP
#define SB_LOGGER_DELIVERY_ASYNC_HPP

// Queues records. A worker thread writes them where the platform has threads; elsewhere poll() does.
#include <cstddef>
#include <string_view>

#include "logger/delivery/ByteQueue.hpp"
#include "logger/platform/Concept.hpp"

namespace sb::logger::delivery {

template <typename Link, std::size_t Bytes, std::size_t MaxRecord, bool Block>
class Async {
  using Platform = typename Link::Platform;
  static_assert(!Block || Platform::has_threads, "Async: blocking on a full queue needs a platform with threads");

 public:
  static void deliver(std::string_view record) {
    if constexpr (Platform::has_threads) {
      auto& thread = worker();
      while (!queue_.try_push(record)) {
        if constexpr (!Block) {
          queue_.count_drop();
          return;
        } else {
          thread.notify();
          Platform::yield();
        }
      }
      thread.notify();
    } else if (!queue_.try_push(record)) {
      queue_.count_drop();
    }
  }

  // Writes what is queued and returns how many records that was. Only for platforms without threads; with them the
  // worker does this.
  static auto poll() -> std::size_t {
    std::size_t count = 0;
    if constexpr (!Platform::has_threads) {
      while (drain_one()) ++count;
    }
    return count;
  }

  static void flush() {
    if constexpr (Platform::has_threads) {
      worker().wait_idle();
    } else {
      poll();
    }
    Link::with_transport([] { Link::transport.flush(); });
  }

  // Records lost because the queue was full.
  static auto dropped() -> std::size_t { return queue_.dropped(); }

 private:
  // Sends the oldest queued record. It stays queued if the transport cannot be had now.
  static auto drain_one() -> bool {
    char record[MaxRecord];
    bool sent = false;
    Link::with_transport([&] {  // other sinks may write to the same transport
      const std::size_t size = queue_.pop(record);
      if (size > 0) {
        Link::frame({record, size}, [](std::string_view bytes) { Link::transport.write(bytes); });
        sent = true;
      }
    });
    return sent;
  }

  // Created on first use, after the transport was opened, so that it is drained before the transport is destroyed.
  static auto worker() -> auto& {
    static typename Platform::Worker instance{&drain_one};
    return instance;
  }

  static inline ByteQueue<Bytes, typename Platform::Lock> queue_;
};

}  // namespace sb::logger::delivery

#endif  // SB_LOGGER_DELIVERY_ASYNC_HPP
