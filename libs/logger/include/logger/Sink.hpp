#ifndef SB_LOGGER_SINK_HPP
#define SB_LOGGER_SINK_HPP

// Where records go and how. A sink is built from options, each from a different category, in any order.
#include <concepts>
#include <cstddef>
#include <string_view>
#include <type_traits>

#include "logger/Config.hpp"
#include "logger/delivery/Async.hpp"
#include "logger/delivery/Buffered.hpp"
#include "logger/delivery/Direct.hpp"
#include "logger/encode/Clock.hpp"
#include "logger/framing/Cobs.hpp"
#include "logger/framing/Lines.hpp"
#include "logger/platform/Concept.hpp"
#include "logger/transport/Serial.hpp"
#if SB_LOGGER_OS
#include "logger/platform/Posix.hpp"
#include "logger/transport/Console.hpp"
#include "logger/transport/File.hpp"
#endif

namespace sb::logger {

enum class Category { Transport, Encoding, Delivery, Platform, RecordSize, Unknown };

// --- Transports ---
using transport::Serial;
#if SB_LOGGER_OS
using transport::Console;
using transport::File;
#endif

template <typename T>
concept IsTransport = requires(T t, std::string_view bytes) {
  t.write(bytes);
  t.flush();
};

// --- Encodings ---
using encode::Timestamp;
using encode::Uptime;

template <typename T>
concept IsClock = requires(char (&out)[24]) {
  { T::format(std::uint64_t{}, out) } -> std::same_as<std::string_view>;
  { T::width } -> std::convertible_to<std::size_t>;
};

// One line of text per record, stamped by Clock.
template <IsClock ClockT = Timestamp>
struct Text {
  static constexpr Category category = Category::Encoding;
  static constexpr bool binary = false;
  using Clock = ClockT;
  template <std::size_t Record>
  using Framing = framing::Lines;
};

// What a binary record says about time.
enum class Stamp { None, Uptime };

// Call site ids and raw arguments, turned into text on the host. The stream is COBS-framed with a CRC, and names the
// sending build every ResendMs.
template <Stamp StampV = Stamp::None, std::uint32_t ResendMs = 5000>
struct Binary {
  static constexpr Category category = Category::Encoding;
  static constexpr bool binary = true;
  static constexpr Stamp stamp = StampV;
  template <std::size_t Record>
  using Framing = framing::Cobs<ResendMs, Record>;
};

// --- Record size ---
// The largest record, in bytes. It sizes a buffer on the stack of every log statement.
template <std::size_t Size>
struct MaxRecord {
  static_assert(Size >= 160 && Size <= 65535, "MaxRecord<Size>: Size must be between 160 and 65535");
  static constexpr Category category = Category::RecordSize;
  static constexpr std::size_t size = Size;
};

// --- Deliveries ---
// What Async does when its queue is full.
enum class Overflow { Default, Block, Drop };

struct Direct {
  static constexpr Category category = Category::Delivery;
  template <typename Link, std::size_t Record>
  using Apply = delivery::Direct<Link>;
};

template <std::size_t Size>
struct Buffered {
  static_assert(Size > 0, "Buffered<Size>: Size must be at least 1 byte");
  static constexpr Category category = Category::Delivery;
  template <typename Link, std::size_t Record>
  using Apply = delivery::Buffered<Link, Size, Record>;
};

// Default blocks where there are threads to make room, and drops where there are none.
template <std::size_t Bytes = 65536, Overflow Policy = Overflow::Default>
struct Async {
  static constexpr Category category = Category::Delivery;
  template <typename Link, std::size_t Record>
  struct Checked {
    static_assert(Bytes >= Record + 2, "Async<Bytes>: the queue is too small for one record");
    using type = delivery::Async<Link, Bytes, Record,
                                 Policy == Overflow::Block ||
                                     (Policy == Overflow::Default && Link::Platform::has_threads)>;
  };
  template <typename Link, std::size_t Record>
  using Apply = typename Checked<Link, Record>::type;
};

namespace detail {

struct NoTransport {};
struct NoPlatform {
  struct Lock {
    void lock() {}
    void unlock() {}
  };
  static constexpr bool has_threads = false;
  static auto context_id() -> std::uint64_t { return 0; }  // for loggers on a NullSink
};

#if SB_LOGGER_OS
using DefaultTransport = Console;
using DefaultPlatform = platform::Posix;
#else
using DefaultTransport = NoTransport;
using DefaultPlatform = NoPlatform;
#endif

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

// One transport and one lock per transport type, so that every sink using a transport shares them.
template <typename T, typename P>
struct Shared {
  static inline T transport{};
  static inline typename P::Lock lock{};
  static inline bool busy = false;  // used without threads, see Link::with_transport
  static inline std::size_t refused = 0;
};

// What a delivery writes through: the shared transport, and how records are framed on it.
template <typename T, typename P, typename Framing>
struct Link {
  using Platform = P;
  static constexpr T& transport = Shared<T, P>::transport;
  static constexpr typename P::Lock& lock = Shared<T, P>::lock;

  static constexpr auto max_output(std::size_t record) -> std::size_t { return Framing::max_output(record); }

  // Runs send() as the only user of the transport. With threads it holds the lock, so others wait their turn. Without
  // them the lock may mask interrupts and sending is slow, so the lock only guards a flag that claims the transport.
  // Whoever finds it claimed (it has interrupted a send) cannot wait: send() is not run and this returns false.
  template <typename Send>
  static auto with_transport(Send&& send) -> bool {
    if constexpr (P::has_threads) {
      const platform::Guard guard{lock};
      send();
    } else {
      {
        const platform::Guard guard{lock};
        if (Shared<T, P>::busy) return false;
        Shared<T, P>::busy = true;
      }
      send();
      const platform::Guard guard{lock};
      Shared<T, P>::busy = false;
    }
    return true;
  }

  // A record that was lost because the transport was claimed.
  static void count_refused() {
    const platform::Guard guard{lock};
    ++Shared<T, P>::refused;
  }
  static auto refused() -> std::size_t {
    const platform::Guard guard{lock};
    return Shared<T, P>::refused;
  }

  // Passes the bytes that carry this record to write().
  template <typename Write>
  static void frame(std::string_view record, Write&& write) {
    Framing::template emit<Shared<T, P>, P>(record, write);
  }
};

}  // namespace detail

template <typename... Options>
struct Sink {
  static_assert(detail::count_of<Category::Unknown, Options...> == 0,
                "Sink: an option is not a transport, encoding, delivery, platform or record size");
  static_assert(detail::count_of<Category::Transport, Options...> <= 1, "Sink: more than one transport");
  static_assert(detail::count_of<Category::Encoding, Options...> <= 1, "Sink: more than one encoding");
  static_assert(detail::count_of<Category::Delivery, Options...> <= 1, "Sink: more than one delivery");
  static_assert(detail::count_of<Category::Platform, Options...> <= 1, "Sink: more than one platform");
  static_assert(detail::count_of<Category::RecordSize, Options...> <= 1, "Sink: more than one record size");

  using Transport = typename detail::Select<Category::Transport, detail::DefaultTransport, Options...>::type;
  using Platform = typename detail::Select<Category::Platform, detail::DefaultPlatform, Options...>::type;
  static_assert(!std::is_same_v<Transport, detail::NoTransport>, "Sink: this target has no default transport");
  static_assert(!std::is_same_v<Platform, detail::NoPlatform>, "Sink: this target has no default platform");

  using Encoding = typename detail::Select<Category::Encoding, Text<>, Options...>::type;
  static constexpr std::size_t max_record =
      detail::Select<Category::RecordSize, MaxRecord<512>, Options...>::type::size;
  using DeliveryOption = typename detail::Select<Category::Delivery, Direct, Options...>::type;
  // Buffers and queues are keyed by transport and delivery, so sinks that agree on both share them.
  using Link = detail::Link<Transport, Platform, typename Encoding::template Framing<max_record>>;
  using Delivery = typename DeliveryOption::template Apply<Link, max_record>;

  static constexpr bool enabled = true;

  // A transport that has to be opened is opened by the first log statement that reaches it.
  static void open() {
    if constexpr (requires { Link::transport.open(); }) {
      Link::transport.open();
    }
  }
  static void write(std::string_view record) { Delivery::deliver(record); }
  static void flush() { Delivery::flush(); }
  // Writes queued records on a platform without threads, and returns how many.
  static auto poll() -> std::size_t { return Delivery::poll(); }
  // Records lost: to a full queue, or without threads because they were logged in the middle of a send.
  static auto dropped() -> std::size_t { return Delivery::dropped(); }
};

using ConsoleSink = Sink<>;

// Discards everything. Point a sink alias here to switch a destination off without touching the call sites.
struct NullSink {
  using Encoding = Text<>;
  using Platform = detail::DefaultPlatform;
  static constexpr std::size_t max_record = 0;
  static constexpr bool enabled = false;
  static void flush() {}
  static auto poll() -> std::size_t { return 0; }
  static auto dropped() -> std::size_t { return 0; }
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
