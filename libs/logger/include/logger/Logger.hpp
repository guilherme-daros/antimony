#ifndef SB_LOGGER_LOGGER_HPP
#define SB_LOGGER_LOGGER_HPP

// The front end: filters by level, captures the call site and passes each record to a sink.
#include <atomic>
#include <cstdint>
#include <source_location>
#include <string_view>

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
  static_assert(!is_binary || Domain.size() < sizeof(wire::MetadataEntry::domain),
                "Logger: the domain does not fit in the metadata of a binary record");

  template <Level level_v, types::StringLiteral file_v, uint32_t line_v>
  class LogImpl {
    using Platform = typename SinkT::Platform;
    using Stream = typename detail::TextStreamFor<Platform>::type;

   public:
    explicit LogImpl(const uint64_t id, std::string_view path = {})
        : enabled_(logging_level.load(std::memory_order_relaxed) >= level_v), stream_(record_) {
      SinkT::open();
      if (!enabled_) {
        return;
      }
      if constexpr (is_binary) {
        encode::begin_packet(record_);
      } else {
        using Clock = typename SinkT::Encoding::Clock;
        char time[24];
        encode::write_prefix(record_, Clock::template now<Platform>(time), Clock::width, id, Domain.view(), level_v,
                             encode::file_name(path));
      }
    }

    LogImpl(const LogImpl&) = delete;
    auto operator=(const LogImpl&) -> LogImpl& = delete;

    ~LogImpl() {
      if (!enabled_) {
        return;
      }

      if constexpr (is_binary) {
        using Meta = encode::LogMetadata<Domain, level_v, file_v, line_v>;
        encode::finish_packet(record_, encode::log_id(Meta::entry_ptr()));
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
      static_assert(!is_binary, "Binary logs cannot take stream manipulators yet");
      if (enabled_) {
        stream_.put(manipulator);
      }
      return *this;
    }
#endif

   private:
    Record<SinkT::max_record> record_;
    const bool enabled_;
    Stream stream_;
  };

  template <Level level_v>
  static constexpr bool compiled_in = SinkT::enabled && level_v <= Floor;

  // Text records take the caller's location at run time. An explicit file_v (see SB_LOG) takes precedence.
  template <Level level_v, types::StringLiteral file_v, uint32_t line_v>
  static auto text_line(uint64_t id, const std::source_location& loc) {
    if constexpr (compiled_in<level_v>) {
      const std::string_view path = file_v.view() == "?" ? std::string_view{loc.file_name()} : file_v.view();
      return LogImpl<level_v, file_v, line_v>(id, path);
    } else {
      return detail::NullLine{};
    }
  }

  // Binary records need the location at compile time: use SB_LOG, otherwise it is recorded as "?:0".
  template <Level level_v, types::StringLiteral file_v, uint32_t line_v>
  static auto binary_line(uint64_t id) {
    if constexpr (compiled_in<level_v>) {
      return LogImpl<level_v, file_v, line_v>(id);
    } else {
      return detail::NullLine{};
    }
  }

  static auto context_id() -> uint64_t { return SinkT::Platform::context_id(); }

 public:
  static inline std::atomic<Level> logging_level{Level::Info};

  static void flush() { SinkT::flush(); }

#define SB_LOGGER_LEVEL_FUNCTIONS(NAME)                                                                  \
  template <types::StringLiteral file_v = "?", uint32_t line_v = 0>                                      \
  static auto NAME(const uint64_t id = context_id(),                                                     \
                   const std::source_location loc = std::source_location::current())                      \
    requires(!is_binary)                                                                                 \
  {                                                                                                      \
    return text_line<Level::NAME, file_v, line_v>(id, loc);                                              \
  }                                                                                                      \
  template <types::StringLiteral file_v = "?", uint32_t line_v = 0>                                      \
  static auto NAME(const uint64_t id = context_id())                                                     \
    requires(is_binary)                                                                                  \
  {                                                                                                      \
    return binary_line<Level::NAME, file_v, line_v>(id);                                                 \
  }

  SB_LOGGER_LEVEL_FUNCTIONS(Debug)
  SB_LOGGER_LEVEL_FUNCTIONS(Info)
  SB_LOGGER_LEVEL_FUNCTIONS(Warning)
  SB_LOGGER_LEVEL_FUNCTIONS(Error)
#undef SB_LOGGER_LEVEL_FUNCTIONS
};

}  // namespace sb::logger

// Logs with the call site fixed at compile time, which binary sinks need: SB_LOG(MyLogger, Info) << "..."_d;
#define SB_LOG(logger, level, ...) logger::template level<__FILE__, __LINE__>(__VA_ARGS__)

#endif  // SB_LOGGER_LOGGER_HPP
