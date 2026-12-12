#ifndef SB_LOGGER_LOGGER_HPP
#define SB_LOGGER_LOGGER_HPP

// The front end: filters by level, captures the call site and passes each record to a delivery.
#include <cstdint>
#include <source_location>
#include <sstream>
#include <string_view>
#include <type_traits>

#include "Level.hpp"
#include "config/Async.hpp"
#include "config/Buffer.hpp"
#include "config/Defer.hpp"
#include "config/Output.hpp"
#include "config/Timing.hpp"
#include "delivery/Buffered.hpp"
#include "delivery/Direct.hpp"
#include "encode/Text.hpp"
#include "platform/Posix.hpp"

#include "types/StringLiteral.hpp"

namespace sb::logger {

namespace utils {
inline auto get_thread_id() -> uint64_t { return platform::Posix::context_id(); }
}  // namespace utils

constexpr auto is_async = []<typename T>() { return std::is_same_v<T, config::Async>; };
constexpr auto is_defer = []<typename T>() { return std::is_same_v<T, config::Defer>; };

template <types::StringLiteral domain, typename... Configs>
class Logger {
  using Output = config::Output<Configs...>;
  using Timing = config::Timing<Configs...>;

  static constexpr bool has_async = sb::meta::any_of<is_async, Configs...>;
  static constexpr bool has_defer = sb::meta::any_of<is_defer, Configs...>;
  static constexpr std::size_t buffer_size = config::Buffer<Configs...>::max_size;

  static Output output_;

  // Binary records ignore the buffer option.
  using Delivery = std::conditional_t<
      has_async, delivery::Async<output_>,
      std::conditional_t<(buffer_size > 0 && !has_defer), delivery::Buffered<output_, buffer_size>,
                         delivery::Direct<output_>>>;

  template <Level level_v, types::StringLiteral file_v, uint32_t line_v>
  class LogImpl {
   public:
    explicit LogImpl(const uint64_t id, std::string_view path = {})
        : id_(id), timing_(), enabled_(logging_level >= level_v) {
      output_.stream();  // a file is opened by its first log statement, even a filtered one
      if constexpr (!has_defer) {
        if (enabled_) {
          file_ = encode::file_name(path);
        }
      }
    }

    ~LogImpl() {
      if (!enabled_) {
        return;
      }

      if constexpr (has_defer) {
        using Meta = config::LogMetadata<domain, level_v, file_v, line_v>;
        Delivery::deliver(encode::make_packet(encode::log_id(Meta::entry_ptr()), os.str()));
      } else {
        Delivery::deliver(encode::format_line(timing_.get(), timing_.width(), id_, domain.data, level_v, file_,
                                              os.str()));
      }
    }

    template <typename T>
    LogImpl &operator<<(const T &token) {
      if (enabled_) {
        if constexpr (has_defer) {
          config::detail::serialize_arg(os, token);
        } else {
          os << token;
        }
      }
      return *this;
    }

   private:
    std::ostringstream os;
    std::string_view file_;
    const uint64_t id_;
    const Timing timing_;
    const bool enabled_;
  };

 public:
  static Level logging_level;

  static void flush() { Delivery::flush(); }

  // Text output takes the caller's location at run time. An explicit file_v (see SB_LOG) takes precedence.
  template <types::StringLiteral file_v = "?", uint32_t line_v = 0>
  static auto Debug(const uint64_t id = utils::get_thread_id(),
                   const std::source_location loc = std::source_location::current())
    requires(!has_defer)
  {
    const std::string_view path = file_v.view() == "?" ? std::string_view{loc.file_name()} : file_v.view();
    return LogImpl<Level::Debug, file_v, line_v>(id, path);
  }

  // Deferred output needs the location at compile time: use SB_LOG, otherwise it is recorded as "?:0".
  template <types::StringLiteral file_v = "?", uint32_t line_v = 0>
  static auto Debug(const uint64_t id = utils::get_thread_id())
    requires(has_defer)
  {
    return LogImpl<Level::Debug, file_v, line_v>(id);
  }

  template <types::StringLiteral file_v = "?", uint32_t line_v = 0>
  static auto Info(const uint64_t id = utils::get_thread_id(),
                  const std::source_location loc = std::source_location::current())
    requires(!has_defer)
  {
    const std::string_view path = file_v.view() == "?" ? std::string_view{loc.file_name()} : file_v.view();
    return LogImpl<Level::Info, file_v, line_v>(id, path);
  }

  template <types::StringLiteral file_v = "?", uint32_t line_v = 0>
  static auto Info(const uint64_t id = utils::get_thread_id())
    requires(has_defer)
  {
    return LogImpl<Level::Info, file_v, line_v>(id);
  }

  template <types::StringLiteral file_v = "?", uint32_t line_v = 0>
  static auto Warning(const uint64_t id = utils::get_thread_id(),
                     const std::source_location loc = std::source_location::current())
    requires(!has_defer)
  {
    const std::string_view path = file_v.view() == "?" ? std::string_view{loc.file_name()} : file_v.view();
    return LogImpl<Level::Warning, file_v, line_v>(id, path);
  }

  template <types::StringLiteral file_v = "?", uint32_t line_v = 0>
  static auto Warning(const uint64_t id = utils::get_thread_id())
    requires(has_defer)
  {
    return LogImpl<Level::Warning, file_v, line_v>(id);
  }

  template <types::StringLiteral file_v = "?", uint32_t line_v = 0>
  static auto Error(const uint64_t id = utils::get_thread_id(),
                   const std::source_location loc = std::source_location::current())
    requires(!has_defer)
  {
    const std::string_view path = file_v.view() == "?" ? std::string_view{loc.file_name()} : file_v.view();
    return LogImpl<Level::Error, file_v, line_v>(id, path);
  }

  template <types::StringLiteral file_v = "?", uint32_t line_v = 0>
  static auto Error(const uint64_t id = utils::get_thread_id())
    requires(has_defer)
  {
    return LogImpl<Level::Error, file_v, line_v>(id);
  }
};

template <types::StringLiteral domain, typename... Configs>
Level Logger<domain, Configs...>::logging_level = Level::Info;

template <types::StringLiteral domain, typename... Configs>
config::Output<Configs...> Logger<domain, Configs...>::output_;

}  // namespace sb::logger

// Logs with the call site fixed at compile time, which deferred loggers need: SB_LOG(MyLogger, Info) << "..."_d;
#define SB_LOG(logger, level, ...) logger::template level<__FILE__, __LINE__>(__VA_ARGS__)

#include "specializations/Disable.hpp"

#endif  // SB_LOGGER_LOGGER_HPP
