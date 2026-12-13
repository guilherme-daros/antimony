#ifndef SB_EVENT_LISTENER_HPP
#define SB_EVENT_LISTENER_HPP

// Composes the registry of an event with the delivery of its callbacks.
#include <cstdint>
#include <exception>
#include <memory>

#include "delivery/Pool.hpp"
#include "dispatch/Registry.hpp"
#include "logger/Level.hpp"
#include "logger/Logger.hpp"
#include "logger/Sink.hpp"
#include "types/Typename.hpp"

namespace sb::event {

class Notifier;

template <typename T>
class Listener {
  static constexpr auto kName = sb::types::Typename<T>::get();

  using Registry = dispatch::Registry<T>;
  using Delivery = delivery::Pool<T>;
  using EventLogger = sb::logger::Logger<kName, sb::logger::ConsoleSink, sb::logger::Level::Warning>;

 public:
  static auto Add(std::uintptr_t key, T* target) -> std::shared_ptr<Subscription<T>> {
    return Registry::add(key, target);
  }

  static auto Remove(std::uintptr_t key) -> void { Registry::remove(key); }

  static auto Notify(auto... args) -> void {
    for (auto const& subscription : Registry::snapshot()) {
      Delivery::post([subscription, args...]() { Call(*subscription, args...); });
    }
  }

  static auto NotifySync(auto... args) -> void {
    for (auto const& subscription : Registry::snapshot()) {
      Call(*subscription, args...);
    }
  }

  static auto Wait() -> void { Delivery::wait(); }

  static auto notify_list() -> typename Registry::List& { return Registry::list(); }

 private:
  static auto Call(Subscription<T>& subscription, auto const&... args) -> void {
    try {
      subscription.Invoke([&](T& listener) { listener(args...); });
    } catch (const std::exception& e) {
      EventLogger::Error() << e.what();
    } catch (...) {
      EventLogger::Error() << "Unknown exception caught";
    }
  }
};

}  // namespace sb::event

#endif  // SB_EVENT_LISTENER_HPP
