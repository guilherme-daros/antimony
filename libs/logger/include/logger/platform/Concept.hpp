#ifndef SB_LOGGER_PLATFORM_CONCEPT_HPP
#define SB_LOGGER_PLATFORM_CONCEPT_HPP

// What the logger needs from the system it runs on. Later phases add a clock and a build ID.
#include <concepts>
#include <cstdint>

namespace sb::logger::platform {

template <typename P>
concept Platform = requires(typename P::Lock& lock) {
  lock.lock();
  lock.unlock();
  { P::context_id() } -> std::convertible_to<std::uint64_t>;
};

}  // namespace sb::logger::platform

#endif  // SB_LOGGER_PLATFORM_CONCEPT_HPP
