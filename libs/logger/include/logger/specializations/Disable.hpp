#ifndef SB_LOGGER_SPECIALIZATIONS_DISABLE_HPP
#define SB_LOGGER_SPECIALIZATIONS_DISABLE_HPP

#include <ostream>
#include <type_traits>

#include "meta/Meta.hpp"
#include "logger/config/Disable.hpp"
#include "types/StringLiteral.hpp"

namespace sb::logger {

constexpr auto is_disabled = []<typename T>() { return std::is_same_v<T, config::Disable>; };

template <types::StringLiteral domain, typename... Configs>
  requires(sb::meta::any_of<is_disabled, Configs...>)
class Logger<domain, Configs...> {
  class Log {
   public:
    template <typename T>
    Log& operator<<(const T&) {
      return *this;
    }

    void operator<<(std::ostream& (*)(std::ostream&)) {}
  };

 public:
  static inline constexpr auto logging_level = -1;

  template <types::StringLiteral file_v = "?", uint32_t line_v = 0>
  static auto Debug(const uint64_t = 0) -> Log {
    return {};
  }
  template <types::StringLiteral file_v = "?", uint32_t line_v = 0>
  static auto Info(const uint64_t = 0) -> Log {
    return {};
  }
  template <types::StringLiteral file_v = "?", uint32_t line_v = 0>
  static auto Warning(const uint64_t = 0) -> Log {
    return {};
  }
  template <types::StringLiteral file_v = "?", uint32_t line_v = 0>
  static auto Error(const uint64_t = 0) -> Log {
    return {};
  }
};

}  // namespace sb::logger

#endif  // SB_LOGGER_SPECIALIZATIONS_DISABLE_HPP
