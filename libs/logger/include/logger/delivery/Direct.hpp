#ifndef SB_LOGGER_DELIVERY_DIRECT_HPP
#define SB_LOGGER_DELIVERY_DIRECT_HPP

// Writes each record on the calling thread, at once.
#include <ios>
#include <mutex>
#include <string_view>

namespace sb::logger::delivery {

template <auto& Transport>
struct Direct {
  static void deliver(std::string_view record) {
    std::scoped_lock lock{Transport.mutex()};
    Transport.stream().write(record.data(), static_cast<std::streamsize>(record.size()));
    Transport.stream().flush();
  }

  static void flush() {}
};

}  // namespace sb::logger::delivery

#endif  // SB_LOGGER_DELIVERY_DIRECT_HPP
