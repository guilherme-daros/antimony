#ifndef SB_EVENT_PLATFORM_POSIX_HPP
#define SB_EVENT_PLATFORM_POSIX_HPP

#include <condition_variable>
#include <cstdint>
#include <mutex>

#include "Concept.hpp"

namespace sb::event::platform {

struct Posix {
  using Lock = std::mutex;
  using Condition = std::condition_variable_any;
  static constexpr bool has_threads = true;

  static auto context_id() -> std::uintptr_t {
    static thread_local char marker;
    return reinterpret_cast<std::uintptr_t>(&marker);
  }
};

static_assert(Platform<Posix>);

}  // namespace sb::event::platform

#endif  // SB_EVENT_PLATFORM_POSIX_HPP
