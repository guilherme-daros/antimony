#ifndef SB_LOGGER_TRANSPORT_SERIAL_HPP
#define SB_LOGGER_TRANSPORT_SERIAL_HPP

// A transport over your own byte port: a UART, a USB endpoint, a buffer in a test.
#include <cstddef>
#include <span>
#include <string_view>

namespace sb::logger::transport {

template <typename Port>
struct Serial {
  static_assert(requires(std::span<const std::byte> bytes) { Port::write(bytes); },
                "Serial<Port>: Port needs static void write(std::span<const std::byte>)");

  static void write(std::string_view bytes) {
    Port::write(std::as_bytes(std::span{bytes.data(), bytes.size()}));
  }

  static void flush() {
    if constexpr (requires { Port::flush(); }) {
      Port::flush();
    }
  }
};

}  // namespace sb::logger::transport

#endif  // SB_LOGGER_TRANSPORT_SERIAL_HPP
