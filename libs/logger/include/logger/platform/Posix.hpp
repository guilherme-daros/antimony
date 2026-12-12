#ifndef SB_LOGGER_PLATFORM_POSIX_HPP
#define SB_LOGGER_PLATFORM_POSIX_HPP

#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>

#include "Concept.hpp"

namespace sb::logger::platform {

struct Posix {
  using Lock = std::mutex;

  // A short number that tells threads apart in the output.
  static auto context_id() -> std::uint64_t {
    return std::hash<std::thread::id>{}(std::this_thread::get_id()) % 1000000;
  }
};

static_assert(Platform<Posix>);

}  // namespace sb::logger::platform

#endif  // SB_LOGGER_PLATFORM_POSIX_HPP
