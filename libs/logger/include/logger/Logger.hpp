#ifndef SB_LOGGER_LOGGER_HPP
#define SB_LOGGER_LOGGER_HPP

// The front end: filters by level, captures the call site and passes each record to a sink.
#include <atomic>
#include <cstdint>
#include <source_location>
#include <string_view>

#include "CallSite.hpp"
#include "Config.hpp"
#include "Level.hpp"
#include "Record.hpp"
#include "Sink.hpp"
#include "encode/Binary.hpp"
#include "encode/Text.hpp"
#include "encode/TextWriter.hpp"

#include "types/StringLiteral.hpp"

#if SB_LOGGER_OS
#include <ostream>
#endif

namespace sb::logger {

namespace detail {
// The platform's own stream where it has one.
template <typename Platform>
struct TextStreamFor {
  using type = TextWriter;
};
template <typename Platform>
  requires requires { typename Platform::TextStream; }
struct TextStreamFor<Platform> {
  using type = typename Platform::TextStream;
};

// What a compiled-out or discarded log statement streams into.
struct NullLine {
  template <typename T>
  auto operator<<(const T&) const -> const NullLine& {
    return *this;
  }
#if SB_LOGGER_OS
  void operator<<(std::ostream& (*)(std::ostream&)) const {}
#endif
};
}  // namespace detail

// Domain names who is logging. Statements less severe than Floor are compiled out.
template <types::StringLiteral Domain, typename SinkT = ConsoleSink, Level Floor = Level::Debug>
class Logger {
  static_assert(detail::is_sink<SinkT>,
                "Logger: the second argument must be a sink. Wrap options in one: Logger<\"x\", Sink<File<\"a.log\">>>");

  static constexpr bool is_binary = SinkT::Encoding::binary;
  static constexpr bool stamped = [] {
    if constexpr (is_binary) {
      static_assert(SB_LOGGER_HAS_SECTIONS, "Binary logging needs GCC 14 or newer, or Clang");
      return SinkT::Encoding::stamp != Stamp::None;
    } else {
      return false;
    }
  }();
  static_assert(!is_binary || Domain.size() < sizeof(wire::MetadataEntry::domain),
                "Logger: the domain does not fit in the metadata of a binary record");

  template <Level level_v>
  class LogImpl {
    using Platform = typename SinkT::Platform;
    using Stream = typename detail::TextStreamFor<Platform>::type;

   public:
    // A text record: the line starts with everything that comes before the message.
    LogImpl(const uint64_t id, std::string_view path)
      requires(!is_binary)
        : enabled_(logging_level.load(std::memory_order_relaxed) >= level_v), stream_(record_) {
      SinkT::open();
      if (enabled_) {
        using Clock = typename SinkT::Encoding::Clock;
        char time[24];
        encode::write_prefix(record_, Clock::template now<Platform>(time), Clock::width, id, Domain.view(), level_v,
                             encode::file_name(path));
      }
    }

    // A binary record: space for the header, which the destructor fills in.
    explicit LogImpl(const CallSite site)
      requires(is_binary)
        : enabled_(logging_level.load(std::memory_order_relaxed) >= level_v), stream_(record_), site_(site) {
      SinkT::open();
      if (enabled_) {
        encode::begin_packet(record_);
        if constexpr (stamped) {
          encode::write_timestamp(record_, static_cast<uint32_t>(Platform::uptime_ms()));
        }
      }
    }

    LogImpl(const LogImpl&) = delete;
    auto operator=(const LogImpl&) -> LogImpl& = delete;

    ~LogImpl() {
      if (!enabled_) {
        return;
      }

      if constexpr (is_binary) {
        using Meta = encode::LogMetadata<Domain, level_v, stamped ? wire::kHasTimestamp : uint8_t{0}>;
        encode::finish_packet(record_, encode::log_id(Meta::entry_ptr()), site_.file_hash, site_.line);
      } else {
        encode::finish_line(record_);
      }
      SinkT::write(record_.view());
    }

    template <typename T>
    auto operator<<(const T& token) -> LogImpl& {
      if (enabled_) {
        if constexpr (is_binary) {
          encode::serialize_arg<Stream, SinkT::max_record>(record_, token);
        } else {
          stream_.put(token);
        }
      }
      return *this;
    }

#if SB_LOGGER_OS
    // std::hex and friends are overloaded names, so they need a parameter type to be picked.
    auto operator<<(std::ios_base& (*manipulator)(std::ios_base&)) -> LogImpl& {
      if (enabled_) {
        if constexpr (is_binary) {
          encode::write_base(record_, manipulator);
        } else {
          stream_.put(manipulator);
        }
      }
      return *this;
    }
#endif

   private:
    Record<SinkT::max_record> record_;
    const bool enabled_;
    Stream stream_;
    CallSite site_{};
  };

  template <Level level_v>
  static constexpr bool compiled_in = SinkT::enabled && level_v <= Floor;

  // A text record takes the caller's file name at run time.
  template <Level level_v>
  static auto text_line(uint64_t id, const std::source_location& loc) {
    if constexpr (compiled_in<level_v>) {
      return LogImpl<level_v>(id, loc.file_name());
    } else {
      return detail::NullLine{};
    }
  }

  // A binary record carries the call site as integers fixed at compile time.
  template <Level level_v>
  static auto binary_line(CallSite site) {
    if constexpr (compiled_in<level_v>) {
      return LogImpl<level_v>(site);
    } else {
      return detail::NullLine{};
    }
  }

  static auto context_id() -> uint64_t { return SinkT::Platform::context_id(); }

 public:
  static inline std::atomic<Level> logging_level{Level::Info};

  static void flush() { SinkT::flush(); }

#define SB_LOGGER_LEVEL_FUNCTIONS(NAME)                                                                 \
  static auto NAME(const uint64_t id = context_id(),                                                    \
                   const std::source_location loc = std::source_location::current())                    \
    requires(!is_binary)                                                                                \
  {                                                                                                     \
    return text_line<Level::NAME>(id, loc);                                                             \
  }                                                                                                     \
  static auto NAME(const CallSite site = CallSite::current())                                           \
    requires(is_binary)                                                                                 \
  {                                                                                                     \
    return binary_line<Level::NAME>(site);                                                              \
  }

  SB_LOGGER_LEVEL_FUNCTIONS(Debug)
  SB_LOGGER_LEVEL_FUNCTIONS(Info)
  SB_LOGGER_LEVEL_FUNCTIONS(Warning)
  SB_LOGGER_LEVEL_FUNCTIONS(Error)
#undef SB_LOGGER_LEVEL_FUNCTIONS
};

}  // namespace sb::logger

#endif  // SB_LOGGER_LOGGER_HPP
