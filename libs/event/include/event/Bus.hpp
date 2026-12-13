#ifndef SB_EVENT_BUS_HPP
#define SB_EVENT_BUS_HPP

// Where and when callbacks run. An event says what happened; its bus is named by `using Bus = ...;` inside the event,
// and is DefaultBus without one. A bus is built from options, each from a different category, in any order.
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

#include "LogErrors.hpp"
#include "delivery/Async.hpp"
#include "delivery/Direct.hpp"
#include "delivery/Queued.hpp"
#include "logger/Config.hpp"
#include "platform/Concept.hpp"
#include "types/StringLiteral.hpp"
#if SB_LOGGER_OS
#include "platform/Posix.hpp"
#endif

namespace sb::event {

enum class Category { Delivery, Platform, SlotSize, Errors, Name, Unknown };

// What Async does when its queue is full.
enum class Overflow { Default, Block, Drop };

// The largest set of arguments a notification can queue, in bytes.
template <std::size_t Size>
struct MaxEvent {
  static_assert(Size > 0, "MaxEvent<Size>: Size must be at least 1 byte");
  static constexpr Category category = Category::SlotSize;
  static constexpr std::size_t size = Size;
};

struct Direct {
  static constexpr Category category = Category::Delivery;
  template <typename Tag, typename Platform, std::size_t SlotSize>
  using Apply = delivery::DirectDelivery;
};

// Holds up to Slots notifications until Bus::poll(). More are dropped and counted.
template <std::size_t Slots = 16>
struct Queued {
  static_assert(Slots > 0, "Queued<Slots>: Slots must be at least 1");
  static constexpr Category category = Category::Delivery;
  template <typename Tag, typename Platform, std::size_t SlotSize>
  using Apply = delivery::QueuedDelivery<Tag, Platform, Slots, SlotSize>;
};

// One thread per bus runs the callbacks. Default blocks the sender while the queue is full.
template <std::size_t Slots = 64, Overflow Policy = Overflow::Default>
struct Async {
  static_assert(Slots > 0, "Async<Slots>: Slots must be at least 1");
  static constexpr Category category = Category::Delivery;
  template <typename Tag, typename Platform, std::size_t SlotSize>
  struct Checked {
    static_assert(Platform::has_threads, "Async: needs a platform with threads; use Queued and call poll()");
    using type = delivery::AsyncDelivery<Tag, Platform, Slots, SlotSize, Policy != Overflow::Drop>;
  };
  template <typename Tag, typename Platform, std::size_t SlotSize>
  using Apply = typename Checked<Tag, Platform, SlotSize>::type;
};

// What a listener threw. Handler has `template <typename Event> static void error(std::string_view)`.
template <typename Handler>
struct OnError {
  static constexpr Category category = Category::Errors;
  using Type = Handler;
};

// Tells apart two buses with otherwise equal options: buses of the same type share their queue and thread.
template <types::StringLiteral Value>
struct Name {
  static constexpr Category category = Category::Name;
};

namespace detail {

struct NoHandler {};

#if SB_LOGGER_OS
using DefaultPlatform = platform::Posix;
using DefaultErrors = OnError<LogErrors<>>;
#else
struct NoPlatform {
  struct Lock {
    void lock() {}
    void unlock() {}
  };
  static constexpr bool has_threads = false;
  static auto context_id() -> std::uintptr_t { return 0; }
};
using DefaultPlatform = NoPlatform;
using DefaultErrors = OnError<NoHandler>;
#endif

template <typename T>
consteval auto category_of() -> Category {
  if constexpr (requires { T::category; }) {
    return T::category;
  } else if constexpr (platform::Platform<T>) {
    return Category::Platform;
  } else {
    return Category::Unknown;
  }
}

template <Category C, typename Default, typename... Options>
struct Select {
  using type = Default;
};

template <Category C, typename Default, typename First, typename... Rest>
struct Select<C, Default, First, Rest...> {
  using type = typename std::conditional_t<category_of<First>() == C, std::type_identity<First>,
                                           Select<C, Default, Rest...>>::type;
};

template <Category C, typename... Options>
inline constexpr std::size_t count_of = (std::size_t{0} + ... + (category_of<Options>() == C ? 1 : 0));

}  // namespace detail

template <typename... Options>
struct Bus {
  static_assert(detail::count_of<Category::Unknown, Options...> == 0,
                "Bus: an option is not a delivery, platform, slot size, error handler or name");
  static_assert(detail::count_of<Category::Delivery, Options...> <= 1, "Bus: more than one delivery");
  static_assert(detail::count_of<Category::Platform, Options...> <= 1, "Bus: more than one platform");
  static_assert(detail::count_of<Category::SlotSize, Options...> <= 1, "Bus: more than one slot size");
  static_assert(detail::count_of<Category::Errors, Options...> <= 1, "Bus: more than one error handler");
  static_assert(detail::count_of<Category::Name, Options...> <= 1, "Bus: more than one name");

  using Platform = typename detail::Select<Category::Platform, detail::DefaultPlatform, Options...>::type;
  using Handler = typename detail::Select<Category::Errors, detail::DefaultErrors, Options...>::type::Type;
  static_assert(!std::is_same_v<Handler, detail::NoHandler>,
                "Bus: this target has no console, so name an error handler with OnError<...>");

  using DeliveryOption = typename detail::Select<
      Category::Delivery, std::conditional_t<Platform::has_threads, Async<>, Queued<>>, Options...>::type;
  static constexpr std::size_t max_event =
      detail::Select<Category::SlotSize, MaxEvent<64>, Options...>::type::size;
  // A slot also holds the mark that says which listeners a notification is for.
  using Delivery = typename DeliveryOption::template Apply<Bus, Platform, max_event + alignof(std::max_align_t)>;

  static constexpr bool enabled = true;

  // Waits for the notifications queued so far. False, at once, from inside a callback of this bus.
  static auto wait() -> bool { return Delivery::wait(); }
  // Runs queued notifications of a Queued bus on the caller, and returns how many.
  static auto poll() -> std::size_t { return Delivery::poll(); }
  // Notifications lost to a full queue.
  static auto dropped() -> std::size_t { return Delivery::dropped(); }
  // Creates the thread of an Async bus now rather than at the first notification.
  static void start() { Delivery::start(); }

  // Takes over the task.
  template <typename Task>
  static void post(Task task) {
    Delivery::post(task);
  }

  template <typename Event>
  static void report(std::string_view what) {
    Handler::template error<Event>(what);
  }
};

using DefaultBus = Bus<>;

// Delivers nothing. Point a bus alias here to switch events off without touching the call sites.
struct NullBus {
  using Platform = detail::DefaultPlatform;
  static constexpr bool enabled = false;
  static auto wait() -> bool { return true; }
  static auto poll() -> std::size_t { return 0; }
  static auto dropped() -> std::size_t { return 0; }
  static void start() {}
};

namespace detail {
template <typename Event>
struct BusFor {
  using type = DefaultBus;
};
template <typename Event>
  requires requires { typename Event::Bus; }
struct BusFor<Event> {
  using type = typename Event::Bus;
};
}  // namespace detail

template <typename Event>
using BusOf = typename detail::BusFor<Event>::type;

}  // namespace sb::event

#endif  // SB_EVENT_BUS_HPP
