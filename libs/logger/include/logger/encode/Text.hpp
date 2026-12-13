#ifndef SB_LOGGER_ENCODE_TEXT_HPP
#define SB_LOGGER_ENCODE_TEXT_HPP

// Lays out one line of text output.
#include <charconv>
#include <cstdint>
#include <string_view>

#include "logger/Level.hpp"
#include "logger/Record.hpp"

namespace sb::logger::encode {

inline auto file_name(const std::string_view path) -> std::string_view {
  const auto pos = path.find_last_of("/\\");
  return pos == std::string_view::npos ? path : path.substr(pos + 1);
}

inline void pad(RecordBuffer& record, std::size_t used, std::size_t width) {
  for (; used < width; ++used) {
    record.append(' ');
  }
}

// Everything on a line that comes before the message.
inline void write_prefix(RecordBuffer& record, std::string_view time, std::size_t time_width, std::uint64_t context_id,
                         std::string_view domain, Level level, std::string_view file) {
  char id[24];
  const std::string_view id_text{id, std::to_chars(id, id + sizeof(id), context_id).ptr};

  record.append('[');
  pad(record, time.size(), time_width);
  record.append(time);
  record.append("] [");
  pad(record, id_text.size(), 6);
  record.append(id_text);
  record.append("] ");
  pad(record, domain.size(), 30);
  record.append(domain);
  record.append(' ');
  record.append(to_color(level));
  record.append(' ');
  record.append(to_string(level));
  record.append(" \033[0;m ");
  record.append(file);
  pad(record, file.size(), 20);
  record.append(' ');
}

// A line that did not fit ends in "..." so that the cut can be seen.
inline void finish_line(RecordBuffer& record) {
  record.append('\n');
  if (record.truncated()) {
    record.overwrite_end("...\n");
  }
}

}  // namespace sb::logger::encode

#endif  // SB_LOGGER_ENCODE_TEXT_HPP
