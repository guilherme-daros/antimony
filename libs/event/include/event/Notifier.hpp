#ifndef SB_EVENT_NOTIFIER_HPP
#define SB_EVENT_NOTIFIER_HPP

#include <concepts>
#include <cstddef>
#include <exception>
#include <memory>
#include <ranges>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "Bus.hpp"
#include "dispatch/Registry.hpp"

namespace sb::event {

namespace detail {

template <typename Event, typename Subscriptions, typename... Args>
void Dispatch(const Subscriptions& subscriptions, Args&... args) {
  for (auto const& subscription : subscriptions) {
    try {
      subscription->Invoke([&](Event& listener) { listener(args...); });
    } catch (const std::exception& e) {
      BusOf<Event>::template report<Event>(e.what());
    } catch (...) {
      BusOf<Event>::template report<Event>("Unknown exception caught");
    }
  }
}

}  // namespace detail

// Queues the event on its bus. Copies of the arguments are kept until the listeners of this moment were called.
template <typename Event, typename... Args>
auto Notify(Args&&... args) -> void {
  static_assert(std::invocable<Event&, const std::decay_t<Args>&...>,
                "Notify: the event cannot be called with copies of these arguments; for a reference parameter use "
                "NotifySync");
  static_assert((!std::ranges::view<std::remove_cvref_t<Args>> && ...),
                "Notify: a view would dangle while queued; pass an owning type, or use NotifySync");
  static_assert((std::is_nothrow_move_constructible_v<std::decay_t<Args>> && ...),
                "Notify: the arguments must not throw when moved");
  if constexpr (BusOf<Event>::enabled) {
    BusOf<Event>::post([subscriptions = dispatch::Registry<Event>::snapshot(),
                        values = std::tuple<std::decay_t<Args>...>(std::forward<Args>(args)...)]() {
      std::apply([&](auto const&... value) { detail::Dispatch<Event>(subscriptions, value...); }, values);
    });
  }
}

// Calls the listeners here and now, with the arguments themselves.
template <typename Event, typename... Args>
  requires std::invocable<Event&, std::remove_reference_t<Args>&...>
auto NotifySync(Args&&... args) -> void {
  if constexpr (BusOf<Event>::enabled) {
    detail::Dispatch<Event>(dispatch::Registry<Event>::snapshot(), args...);
  }
}

template <typename Event>
auto listener_count() -> std::size_t {
  return dispatch::Registry<Event>::size();
}

}  // namespace sb::event

#endif  // SB_EVENT_NOTIFIER_HPP
