#ifndef SB_LOGGER_DELIVERY_DIRECT_HPP
#define SB_LOGGER_DELIVERY_DIRECT_HPP

// Writes each record in the caller's context, at once. Link names the transport and the lock that guards it.
#include <cstddef>
#include <string_view>

namespace sb::logger::delivery {

template <typename Link>
struct Direct {
  static void deliver(std::string_view record) {
    const bool sent = Link::with_transport([record] {
      Link::frame(record, [](std::string_view bytes) { Link::transport.write(bytes); });
      Link::transport.flush();
    });
    if (!sent) {
      Link::count_refused();
    }
  }

  static void flush() {}
  static auto poll() -> std::size_t { return 0; }
  static auto dropped() -> std::size_t { return Link::refused(); }
};

}  // namespace sb::logger::delivery

#endif  // SB_LOGGER_DELIVERY_DIRECT_HPP
