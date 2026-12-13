#ifndef SB_EVENT_PLATFORM_POSIX_HPP
#define SB_EVENT_PLATFORM_POSIX_HPP

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>

#include "Concept.hpp"
#include "logger/platform/Posix.hpp"

namespace sb::event::platform {

struct Posix {
  using Lock = std::mutex;
  using Condition = std::condition_variable_any;
  // The logger's worker: a thread that drains a queue each time it is notified.
  using Worker = sb::logger::platform::Posix::Worker;
  static constexpr bool has_threads = true;

  static auto context_id() -> std::uintptr_t {
    static thread_local char marker;
    return reinterpret_cast<std::uintptr_t>(&marker);
  }

  static void yield() { std::this_thread::yield(); }
};

static_assert(Platform<Posix>);

}  // namespace sb::event::platform

#endif  // SB_EVENT_PLATFORM_POSIX_HPP
