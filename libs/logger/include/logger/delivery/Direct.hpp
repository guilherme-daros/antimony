#ifndef SB_LOGGER_DELIVERY_DIRECT_HPP
#define SB_LOGGER_DELIVERY_DIRECT_HPP

// Writes each record in the caller's context, at once. Link names the transport and the lock that guards it.
#include <cstddef>
#include <string_view>

#include "logger/platform/Concept.hpp"

namespace sb::logger::delivery {

template <typename Link>
struct Direct {
  static void deliver(std::string_view record) {
    const platform::Guard guard{Link::lock};
    Link::frame(record, [](std::string_view bytes) { Link::transport.write(bytes); });
    Link::transport.flush();
  }

  static void flush() {}
  static auto poll() -> std::size_t { return 0; }
  static auto dropped() -> std::size_t { return 0; }
};

}  // namespace sb::logger::delivery

#endif  // SB_LOGGER_DELIVERY_DIRECT_HPP
