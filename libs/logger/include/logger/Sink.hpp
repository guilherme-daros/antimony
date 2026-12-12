#ifndef SB_LOGGER_SINK_HPP
#define SB_LOGGER_SINK_HPP

// Where records go and how. A sink is built from options, each from a different category, in any order.
#include <concepts>
#include <cstddef>
#include <mutex>
#include <ostream>
#include <string_view>
#include <type_traits>

#include "delivery/Async.hpp"
#include "delivery/Buffered.hpp"
#include "delivery/Direct.hpp"
#include "encode/Clock.hpp"
#include "platform/Posix.hpp"
#include "transport/Console.hpp"
#include "transport/File.hpp"

namespace sb::logger {

enum class Category { Transport, Encoding, Delivery, Platform, Unknown };

// --- Transports ---
using transport::Console;
using transport::File;

template <typename T>
concept IsTransport = requires(T t) {
  { t.mutex() } -> std::same_as<std::mutex&>;
  { t.stream() } -> std::same_as<std::ostream&>;
};

// --- Encodings ---
using encode::Timestamp;
using encode::Uptime;

template <typename T>
concept IsClock = requires(T t) {
  { t.get() } -> std::same_as<std::string_view>;
  { t.width() } -> std::convertible_to<int>;
};

// One line of text per record, stamped by Clock.
template <IsClock ClockT = Timestamp>
struct Text {
  static constexpr Category category = Category::Encoding;
  static constexpr bool binary = false;
  using Clock = ClockT;
};

// Call site ids and raw arguments, turned into text on the host.
struct Binary {
  static constexpr Category category = Category::Encoding;
  static constexpr bool binary = true;
  using Clock = Timestamp;  // unused: binary records carry no time yet
};

// --- Deliveries ---
struct Direct {
  static constexpr Category category = Category::Delivery;
  template <auto& TransportRef>
  using Apply = delivery::Direct<TransportRef>;
};

template <std::size_t Size>
struct Buffered {
  static_assert(Size > 0, "Buffered<Size>: Size must be at least 1 byte");
  static constexpr Category category = Category::Delivery;
  template <auto& TransportRef>
  using Apply = delivery::Buffered<TransportRef, Size>;
};

template <std::size_t Records = 1024>
struct Async {
  static_assert(Records > 0 && (Records & (Records - 1)) == 0, "Async<Records>: Records must be a power of 2");
  static constexpr Category category = Category::Delivery;
  template <auto& TransportRef>
  using Apply = delivery::Async<TransportRef, Records>;
};

namespace detail {

template <typename T>
consteval auto category_of() -> Category {
  if constexpr (requires { T::category; }) {
    return T::category;
  } else if constexpr (platform::Platform<T>) {
    return Category::Platform;
  } else if constexpr (IsTransport<T>) {
    return Category::Transport;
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

// One instance per transport type, so that every sink using a transport shares it.
template <typename T>
inline T transport_instance{};

}  // namespace detail

template <typename... Options>
struct Sink {
  static_assert(detail::count_of<Category::Unknown, Options...> == 0,
                "Sink: an option is not a transport, encoding, delivery or platform");
  static_assert(detail::count_of<Category::Transport, Options...> <= 1, "Sink: more than one transport");
  static_assert(detail::count_of<Category::Encoding, Options...> <= 1, "Sink: more than one encoding");
  static_assert(detail::count_of<Category::Delivery, Options...> <= 1, "Sink: more than one delivery");
  static_assert(detail::count_of<Category::Platform, Options...> <= 1, "Sink: more than one platform");

  using Transport = typename detail::Select<Category::Transport, Console, Options...>::type;
  using Encoding = typename detail::Select<Category::Encoding, Text<>, Options...>::type;
  using DeliveryOption = typename detail::Select<Category::Delivery, Direct, Options...>::type;
  using Platform = typename detail::Select<Category::Platform, platform::Posix, Options...>::type;
  // Buffers and queues are keyed by transport and delivery, so sinks that agree on both share them.
  using Delivery = typename DeliveryOption::template Apply<detail::transport_instance<Transport>>;

  static constexpr bool enabled = true;

  // A file is opened by the first log statement that reaches it.
  static void open() { detail::transport_instance<Transport>.stream(); }
  static void write(std::string_view record) { Delivery::deliver(record); }
  static void flush() { Delivery::flush(); }
};

using ConsoleSink = Sink<>;

// Discards everything. Point a sink alias here to switch a destination off without touching the call sites.
struct NullSink {
  using Encoding = Text<>;
  using Platform = platform::Posix;
  static constexpr bool enabled = false;
  static void flush() {}
};

namespace detail {
template <typename T>
inline constexpr bool is_sink = false;
template <typename... Options>
inline constexpr bool is_sink<Sink<Options...>> = true;
template <>
inline constexpr bool is_sink<NullSink> = true;
}  // namespace detail

}  // namespace sb::logger

#endif  // SB_LOGGER_SINK_HPP
