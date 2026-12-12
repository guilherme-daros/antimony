#ifndef SB_LOGGER_FRAMING_LINES_HPP
#define SB_LOGGER_FRAMING_LINES_HPP

// Text needs no framing: each record is already a line.
#include <cstddef>
#include <string_view>

namespace sb::logger::framing {

struct Lines {
  static constexpr auto max_output(std::size_t record) -> std::size_t { return record; }

  template <typename Shared, typename Platform, typename Write>
  static void emit(std::string_view record, Write&& write) {
    write(record);
  }
};

}  // namespace sb::logger::framing

#endif  // SB_LOGGER_FRAMING_LINES_HPP
