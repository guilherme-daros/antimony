#ifndef SB_EVENT_PLATFORM_CONCEPT_HPP
#define SB_EVENT_PLATFORM_CONCEPT_HPP

// What sb::event needs from the system it runs on.
#include <concepts>
#include <cstdint>

namespace sb::event::platform {

// Lock guards registries and queues. context_id() tells execution contexts apart: threads, or the main loop and each
// interrupt. has_threads says whether a callback can be waited for.
template <typename P>
concept Platform = requires(typename P::Lock& lock) {
  lock.lock();
  lock.unlock();
  { P::context_id() } -> std::convertible_to<std::uintptr_t>;
  { P::has_threads } -> std::convertible_to<bool>;
};

template <typename Lock>
class Guard {
 public:
  explicit Guard(Lock& lock) : lock_(lock) { lock_.lock(); }
  ~Guard() { lock_.unlock(); }
  Guard(const Guard&) = delete;
  auto operator=(const Guard&) -> Guard& = delete;

 private:
  Lock& lock_;
};

}  // namespace sb::event::platform

#endif  // SB_EVENT_PLATFORM_CONCEPT_HPP
