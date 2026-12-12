#ifndef SB_LOGGER_LOGGER_HPP
#define SB_LOGGER_LOGGER_HPP

// The front end: filters by level, captures the call site and passes each record to a sink.
#include <atomic>
#include <cstdint>
#include <ostream>
#include <source_location>
#include <sstream>
#include <string_view>

#include "Level.hpp"
#include "Sink.hpp"
#include "encode/Binary.hpp"
#include "encode/Text.hpp"

#include "types/StringLiteral.hpp"

namespace sb::logger {

namespace detail {
// What a compiled-out or discarded log statement streams into.
struct NullLine {
  template <typename T>
  auto operator<<(const T&) const -> const NullLine& {
    return *this;
  }
  void operator<<(std::ostream& (*)(std::ostream&)) const {}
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
   public:
    explicit LogImpl(const uint64_t id, std::string_view path = {})
        : id_(id), enabled_(logging_level.load(std::memory_order_relaxed) >= level_v) {
      SinkT::open();
      if constexpr (!is_binary) {
        if (enabled_) {
          file_ = encode::file_name(path);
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
        using Meta = encode::LogMetadata<Domain, level_v, file_v, line_v>;
        SinkT::write(encode::make_packet(encode::log_id(Meta::entry_ptr()), os_.str()));
      } else {
        const typename SinkT::Encoding::Clock clock;
        SinkT::write(encode::format_line(clock.get(), clock.width(), id_, Domain.data, level_v, file_, os_.str()));
      }
    }

    template <typename T>
    auto operator<<(const T& token) -> LogImpl& {
      if (enabled_) {
        if constexpr (is_binary) {
          encode::serialize_arg(os_, token);
        } else {
          os_ << token;
        }
      }
      return *this;
    }

   private:
    std::ostringstream os_;
    std::string_view file_;
    const uint64_t id_;
    const bool enabled_;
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
