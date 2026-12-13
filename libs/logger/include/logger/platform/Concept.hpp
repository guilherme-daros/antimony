#ifndef SB_LOGGER_PLATFORM_CONCEPT_HPP
#define SB_LOGGER_PLATFORM_CONCEPT_HPP

// What the logger needs from the system it runs on.
#include <concepts>
#include <cstdint>

namespace sb::logger::platform {

// Lock guards buffers, queues and transports: a mutex, or masking interrupts. Without threads it is only held briefly,
// never while sending, and a record logged from an interrupt during a send is dropped unless the sink is Async. has_threads says whether the platform
// also provides Worker, yield() and exit-time destructors, as Posix does. Without threads, call Sink::poll().
// A platform may provide `using TextStream = ...;`, constructible from a RecordBuffer& with a put(value) member, to
// format with an iostream of its own.
template <typename P>
concept Platform = requires(typename P::Lock& lock) {
  lock.lock();
  lock.unlock();
  { P::context_id() } -> std::convertible_to<std::uint64_t>;
  { P::now_ms() } -> std::convertible_to<std::uint64_t>;
  { P::uptime_ms() } -> std::convertible_to<std::uint64_t>;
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

}  // namespace sb::logger::platform

#endif  // SB_LOGGER_PLATFORM_CONCEPT_HPP
