#ifndef SB_EVENT_NOTIFIER_HPP
#define SB_EVENT_NOTIFIER_HPP

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <tuple>
#include <type_traits>
#include <utility>
#ifdef __cpp_exceptions
#include <exception>
#endif

#include "Bus.hpp"
#include "dispatch/Registry.hpp"

namespace sb::event {

namespace detail {

template <typename Event>
using RegistryOf = dispatch::Registry<Event, typename BusOf<Event>::Platform>;

// Calls the listeners that had joined by `upto`. What one throws goes to the bus, and the others still run.
template <typename Event, typename... Args>
void Dispatch(std::uint64_t upto, Args&... args) {
  RegistryOf<Event>::visit(upto, [&](Event& listener) {
#ifdef __cpp_exceptions
    try {
      listener(args...);
    } catch (const std::exception& e) {
      BusOf<Event>::template report<Event>(e.what());
    } catch (...) {
      BusOf<Event>::template report<Event>("Unknown exception caught");
    }
#else
    listener(args...);
#endif
  });
}

// What Notify queues.
template <typename Event, typename Values>
struct Notification {
  std::uint64_t upto;
  Values values;

  void operator()() {
    std::apply([this](auto const&... value) { Dispatch<Event>(upto, value...); }, values);
  }
};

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
  using Bus = BusOf<Event>;
  if constexpr (Bus::enabled) {
    using Values = std::tuple<std::decay_t<Args>...>;
    static_assert(sizeof(Values) <= Bus::max_event,
                  "Notify: the arguments do not fit in a slot; give the bus a larger MaxEvent<bytes>");
    Bus::post(detail::Notification<Event, Values>{detail::RegistryOf<Event>::mark(),
                                                  Values(std::forward<Args>(args)...)});
  }
}

// Calls the listeners here and now, with the arguments themselves. Not from an interrupt.
template <typename Event, typename... Args>
  requires std::invocable<Event&, std::remove_reference_t<Args>&...>
auto NotifySync(Args&&... args) -> void {
  if constexpr (BusOf<Event>::enabled) {
    detail::Dispatch<Event>(detail::RegistryOf<Event>::mark(), args...);
  }
}

template <typename Event>
auto listener_count() -> std::size_t {
  return detail::RegistryOf<Event>::size();
}

}  // namespace sb::event

#endif  // SB_EVENT_NOTIFIER_HPP
