// The parts of sb::event that build for a target without an operating system.
#include <cstdint>

#include "event/platform/Concept.hpp"

struct Board {
  struct Lock {
    void lock() {}
    void unlock() {}
  };
  static constexpr bool has_threads = false;
  static auto context_id() -> std::uintptr_t { return 0; }
};

static_assert(sb::event::platform::Platform<Board>);
