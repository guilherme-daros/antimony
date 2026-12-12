#ifndef SB_LOGGER_TRANSPORT_CONSOLE_HPP
#define SB_LOGGER_TRANSPORT_CONSOLE_HPP

#include <iostream>
#include <ostream>

#include "logger/platform/Posix.hpp"

namespace sb::logger::transport {

class Console {
 public:
  using Default = Console;

  auto stream() -> std::ostream& {
    static auto& pStream = std::cout;
    return pStream;
  }

  auto mutex() -> platform::Posix::Lock& { return mtx_; }

 private:
  inline static platform::Posix::Lock mtx_;
};

}  // namespace sb::logger::transport

#endif  // SB_LOGGER_TRANSPORT_CONSOLE_HPP
