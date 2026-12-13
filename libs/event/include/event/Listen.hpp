#ifndef SB_EVENT_LISTEN_HPP
#define SB_EVENT_LISTEN_HPP

#include <cstdint>
#include <memory>
#include <tuple>
#include <utility>
#include "Notifier.hpp"
#include "dispatch/Registry.hpp"

namespace sb::event {
template <typename T>
class Listening;

// Base class of a listener for the events in Ts. Create listeners as Listening<Derived>.
template <typename... Ts>
class Listen : public Ts... {
 public:
  // A listener is registered by address, so it cannot be copied or moved.
  Listen(const Listen&) = delete;
  Listen(Listen&&) = delete;
  auto operator=(const Listen&) -> Listen& = delete;
  auto operator=(Listen&&) -> Listen& = delete;

  // Waits for queued notifications on the buses of the events in Ts. Destruction drops the ones still queued, so call
  // this first if they must be delivered. False, at once, from inside a callback of one of those buses.
  static auto Wait() -> bool { return (BusOf<Ts>::wait() & ...); }

 protected:
  Listen() = default;
  ~Listen() = default;

  // Unsubscribes early: drops queued notifications and waits for running ones. Destruction does this anyway.
  auto StopListening() -> void { (dispatch::Registry<Ts>::remove(key_), ...); }

 private:
  template <typename T>
  friend class Listening;

  // Only Listening<T> implements this, so a listener that would never be registered does not compile.
  virtual auto MustBeWrappedInListening() -> void = 0;

  template <typename Derived>
  auto StartListening(Derived* derived) -> void {
    key_ = reinterpret_cast<std::uintptr_t>(derived);
    ((std::get<std::shared_ptr<Subscription<Ts>>>(subscriptions_) =
          dispatch::Registry<Ts>::add(key_, static_cast<Ts*>(derived))),
     ...);
  }

  // Called before the listener is destroyed. Cancels even what StopListening() already removed, because a
  // callback that unsubscribed itself may still be running.
  auto Detach() -> void {
    StopListening();
    auto cancel = [](auto const& subscription) {
      if (subscription) {
        subscription->Cancel();
      }
    };
    std::apply([&](auto const&... subscription) { (cancel(subscription), ...); }, subscriptions_);
  }

  std::uintptr_t key_ = 0;
  std::tuple<std::shared_ptr<Subscription<Ts>>...> subscriptions_;
};

// A T that listens for as long as it is fully alive: it is registered after T's constructor has finished and
// unregistered before T's destructor starts.
template <typename T>
class Listening final : public T {
 public:
  template <typename... Args>
  explicit Listening(Args&&... args) : T(std::forward<Args>(args)...) {
    try {
      this->StartListening(static_cast<T*>(this));
    } catch (...) {
      this->Detach();
      throw;
    }
  }

  ~Listening() { this->Detach(); }

  // Spelled out so that the forwarding constructor is not picked for a copy or a move.
  Listening(Listening&) = delete;
  Listening(const Listening&) = delete;
  Listening(Listening&&) = delete;

 private:
  auto MustBeWrappedInListening() -> void override {}
};
}  // namespace sb::event

#endif  // SB_EVENT_LISTEN_HPP
