#ifndef SB_EVENT_LISTEN_HPP
#define SB_EVENT_LISTEN_HPP

#include <functional>
#include <utility>
#include "Notifier.hpp"

namespace sb::event {
template <typename... Ts>
class Listen : public Ts... {
 protected:
  template <typename Derived>
  explicit Listen(Derived* derived) {
    (AddListener<Derived, Ts>(derived), ...);
    unregister_ = [derived] { (RemoveListener<Derived, Ts>(derived), ...); };
  }

  ~Listen() { StopListening(); }

  // Unregisters, drops queued notifications and waits for running ones. Call it in the derived destructor:
  // by the time ~Listen runs, the derived members are already gone.
  auto StopListening() -> void {
    if (auto unregister = std::exchange(unregister_, nullptr)) {
      unregister();
    }
  }

  static auto Wait() { (Listener<Ts>::Wait(), ...); }

 private:
  std::function<void()> unregister_;
};
}  // namespace sb::event

#endif  // SB_EVENT_LISTEN_HPP
