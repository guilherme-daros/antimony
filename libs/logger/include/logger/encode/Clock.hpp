#ifndef SB_LOGGER_ENCODE_CLOCK_HPP
#define SB_LOGGER_ENCODE_CLOCK_HPP

// Time stamps for text records.
#include <chrono>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>

namespace sb::logger::encode {

class Uptime {
 public:
  auto get() const -> std::string_view {
    static const auto start = std::chrono::steady_clock::now();
    const auto now = std::chrono::steady_clock::now();

    const auto uptime_s = std::chrono::duration_cast<std::chrono::seconds>(now - start);
    const auto uptime_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - start) % 1000;

    // Use thread_local for the buffer to avoid allocations on every call.
    static thread_local std::string uptime_str;
    uptime_str = std::format("{:>{}}.{:0>3}", uptime_s.count(), seconds_width, uptime_ms.count());
    return uptime_str;
  }
  constexpr auto width() const -> uint8_t { return seconds_width + 1 + milliseconds_width; }

 private:
  static constexpr uint8_t seconds_width = 5;
  static constexpr uint8_t milliseconds_width = 3;
};

class Timestamp {
 public:
  using Default = Timestamp;
  auto get() const -> std::string_view {
    static thread_local std::string timestamp_str;
    timestamp_str = format(std::chrono::system_clock::now());
    return timestamp_str;
  }
  static auto format(std::chrono::system_clock::time_point now) -> std::string {
    const auto s = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()) % 60;
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;

    return std::format("{:%H:%M}:{:0>2}:{:0>3}", now, s.count(), ms.count());
  }
  constexpr auto width() const -> uint8_t { return timestamp_width; }

 private:
  // "HH:MM:SS.ms" -> 8 + 1 + 3 = 12
  static constexpr uint8_t timestamp_width = 12;
};

}  // namespace sb::logger::encode

#endif  // SB_LOGGER_ENCODE_CLOCK_HPP
