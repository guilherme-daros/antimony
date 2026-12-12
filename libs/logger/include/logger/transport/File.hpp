#ifndef SB_LOGGER_TRANSPORT_FILE_HPP
#define SB_LOGGER_TRANSPORT_FILE_HPP

#include <fstream>
#include <ostream>

#include "logger/platform/Posix.hpp"
#include "types/StringLiteral.hpp"

namespace sb::logger::transport {

template <types::StringLiteral FilePath>
class File {
 public:
  auto stream() -> std::ostream& {
    static std::ofstream ofs{FilePath.data, std::ios::out | std::ios::app};
    return ofs;
  }

  auto mutex() -> platform::Posix::Lock& { return mtx_; }

 private:
  inline static platform::Posix::Lock mtx_;
};

}  // namespace sb::logger::transport

#endif  // SB_LOGGER_TRANSPORT_FILE_HPP
