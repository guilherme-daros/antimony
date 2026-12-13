#ifndef SB_LOGGER_TRANSPORT_CONSOLE_HPP
#define SB_LOGGER_TRANSPORT_CONSOLE_HPP

#include <iostream>
#include <string_view>

namespace sb::logger::transport {

struct Console {
  static void write(std::string_view bytes) {
    std::cout.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  }
  static void flush() { std::cout.flush(); }
};

}  // namespace sb::logger::transport

#endif  // SB_LOGGER_TRANSPORT_CONSOLE_HPP
