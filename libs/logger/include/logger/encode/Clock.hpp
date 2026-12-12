#ifndef SB_LOGGER_ENCODE_CLOCK_HPP
#define SB_LOGGER_ENCODE_CLOCK_HPP

// Time stamps for text records. The time itself comes from the platform.
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace sb::logger::encode {

namespace detail {
// Writes value as exactly `digits` decimal digits, ending just before `end`.
inline void write_digits(char* end, std::uint64_t value, int digits) {
  for (; digits > 0; --digits, value /= 10) {
    *--end = static_cast<char>('0' + value % 10);
  }
}
}  // namespace detail

// Time of day, UTC, as HH:MM:SS:mmm.
struct Timestamp {
  static constexpr std::size_t width = 12;

  static auto format(std::uint64_t ms_since_epoch, char (&out)[24]) -> std::string_view {
    const std::uint64_t ms = ms_since_epoch % 86'400'000;
    detail::write_digits(out + 2, ms / 3'600'000, 2);
    out[2] = ':';
    detail::write_digits(out + 5, ms / 60'000 % 60, 2);
    out[5] = ':';
    detail::write_digits(out + 8, ms / 1000 % 60, 2);
    out[8] = ':';
    detail::write_digits(out + 12, ms % 1000, 3);
    return {out, width};
  }

  template <typename Platform>
  static auto now(char (&out)[24]) -> std::string_view {
    return format(Platform::now_ms(), out);
  }
};

// Seconds and milliseconds since start, as "    7.045".
struct Uptime {
  static constexpr std::size_t width = 9;

  static auto format(std::uint64_t ms, char (&out)[24]) -> std::string_view {
    std::uint64_t seconds = ms / 1000;
    int digits = 1;
    for (std::uint64_t rest = seconds; rest >= 10; rest /= 10) ++digits;
    const int field = digits < 5 ? 5 : digits;
    for (int i = 0; i < field; ++i) out[i] = ' ';
    detail::write_digits(out + field, seconds, digits);
    out[field] = '.';
    detail::write_digits(out + field + 4, ms % 1000, 3);
    return {out, static_cast<std::size_t>(field) + 4};
  }

  template <typename Platform>
  static auto now(char (&out)[24]) -> std::string_view {
    return format(Platform::uptime_ms(), out);
  }
};

}  // namespace sb::logger::encode

#endif  // SB_LOGGER_ENCODE_CLOCK_HPP
