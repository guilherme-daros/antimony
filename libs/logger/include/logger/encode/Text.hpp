#ifndef SB_LOGGER_ENCODE_TEXT_HPP
#define SB_LOGGER_ENCODE_TEXT_HPP

// Lays out one line of text output.
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <ios>
#include <sstream>
#include <string>
#include <string_view>

#include "logger/Level.hpp"

namespace sb::logger::encode {

inline auto file_name(const std::string_view path) -> std::string_view {
  constexpr char separator = std::filesystem::path::preferred_separator;
  if (auto pos = path.rfind(separator); pos != std::string_view::npos) {
    return path.substr(pos + 1);
  }
  return path;
}

inline auto format_line(std::string_view time, int time_width, std::uint64_t context_id, const char* domain,
                        Level level, std::string_view file, std::string_view message) -> std::string {
  constexpr auto default_light = std::string_view{"\033[0;m"};
  std::ostringstream out;

  out << "[" << std::setw(time_width) << time << "]";
  out << " ";
  out << "[" << std::setw(6) << context_id << "]";
  out << " ";
  out << std::setw(30) << std::right << domain;
  out << " ";
  out << to_color(level) << " " << to_string(level) << " " << default_light;
  out << " ";
  out << std::setw(20) << std::left << file;
  out << " ";

  std::string line = out.str();
  line.append(message);
  line.push_back('\n');
  return line;
}

}  // namespace sb::logger::encode

#endif  // SB_LOGGER_ENCODE_TEXT_HPP
