#ifndef SB_LOGGER_CALL_SITE_HPP
#define SB_LOGGER_CALL_SITE_HPP

// Where a binary record was logged from, as two integers, so that no file name reaches the device.
#include <cstdint>

#include "logger/wire/Format.hpp"

namespace sb::logger {

struct CallSite {
  std::uint32_t file_hash;
  std::uint32_t line;

  // As a default argument this is evaluated where the function is called, at compile time.
  static consteval auto current(const char* path = __builtin_FILE(), std::uint32_t line = __builtin_LINE())
      -> CallSite {
    return {wire::file_hash(path), line};
  }
};

}  // namespace sb::logger

#endif  // SB_LOGGER_CALL_SITE_HPP
