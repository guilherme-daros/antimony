#ifndef SB_EVENT_LISTEN_HPP
#define SB_EVENT_LISTEN_HPP

#include <array>
#include <cstddef>
#include <utility>
#include "Notifier.hpp"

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
  // Only the call that removes a registration waits, so two callbacks of one listener do not wait for each other.
  void StopListening() { stop(std::index_sequence_for<Ts...>{}); }

 private:
  template <typename T>
  friend class Listening;

  // Only Listening<T> implements this, so a listener that would never be registered does not compile.
  virtual auto MustBeWrappedInListening() -> void = 0;

  template <typename Derived>
  void StartListening(Derived* derived) {
    start(derived, std::index_sequence_for<Ts...>{});
  }

  // Called before the listener is destroyed. Waits even for what StopListening() already removed, because a callback
  // that unsubscribed itself may still be running.
  void Detach() { detach(std::index_sequence_for<Ts...>{}); }

  template <typename Derived, std::size_t... I>
  void start(Derived* derived, std::index_sequence<I...>) {
    (detail::RegistryOf<Ts>::add(nodes_[I], static_cast<Ts*>(derived)), ...);
  }

  template <std::size_t... I>
  void stop(std::index_sequence<I...>) {
    const std::array<bool, sizeof...(Ts)> removed{detail::RegistryOf<Ts>::unlink(nodes_[I])...};
    ((removed[I] ? detail::RegistryOf<Ts>::await(nodes_[I]) : void()), ...);
  }

  template <std::size_t... I>
  void detach(std::index_sequence<I...>) {
    (detail::RegistryOf<Ts>::unlink(nodes_[I]), ...);
    (detail::RegistryOf<Ts>::await(nodes_[I]), ...);
  }

  std::array<dispatch::Node, sizeof...(Ts)> nodes_{};
};

// A T that listens for as long as it is fully alive: it is registered after T's constructor has finished and
// unregistered before T's destructor starts.
template <typename T>
class Listening final : public T {
 public:
  template <typename... Args>
  explicit Listening(Args&&... args) : T(std::forward<Args>(args)...) {
    this->StartListening(static_cast<T*>(this));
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
