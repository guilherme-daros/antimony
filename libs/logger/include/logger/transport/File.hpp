#ifndef SB_LOGGER_TRANSPORT_FILE_HPP
#define SB_LOGGER_TRANSPORT_FILE_HPP

#include <fstream>
#include <string_view>

#include "types/StringLiteral.hpp"

namespace sb::logger::transport {

// Appends to a file, which is opened by the first statement that uses it.
template <types::StringLiteral FilePath>
struct File {
  static void open() { stream(); }
  static void write(std::string_view bytes) {
    stream().write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  }
  static void flush() { stream().flush(); }

 private:
  static auto stream() -> std::ofstream& {
    static std::ofstream file{FilePath.data, std::ios::out | std::ios::app};
    return file;
  }
};

}  // namespace sb::logger::transport

#endif  // SB_LOGGER_TRANSPORT_FILE_HPP
