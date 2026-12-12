#ifndef SB_LOGGER_WIRE_FRAME_HPP
#define SB_LOGGER_WIRE_FRAME_HPP

// How binary records travel over a byte stream. A frame is COBS(type, data, CRC-16) followed by a zero byte. The
// encoded bytes contain no zero, so a receiver that joins late or loses bytes resumes at the next one.
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace sb::logger::wire {

inline constexpr std::uint8_t kProtocolVersion = 2;

enum class FrameType : std::uint8_t {
  Record = 0,  // a PacketHeader and its arguments
  Start = 1,   // the protocol version and the build ID of the sender
};

// CRC-16/CCITT-FALSE, bit by bit: small rather than fast.
constexpr auto crc16(std::string_view bytes, std::uint16_t crc = 0xFFFF) -> std::uint16_t {
  for (const char c : bytes) {
    crc ^= static_cast<std::uint16_t>(static_cast<std::uint8_t>(c)) << 8;
    for (int bit = 0; bit < 8; ++bit) {
      crc = static_cast<std::uint16_t>((crc & 0x8000) != 0 ? (crc << 1) ^ 0x1021 : crc << 1);
    }
  }
  return crc;
}

// The most bytes a frame with `data` bytes of content can take.
constexpr auto max_frame_size(std::size_t data) -> std::size_t {
  const std::size_t body = 1 + data + sizeof(std::uint16_t);
  return body + body / 254 + 1 + 1;  // COBS codes, then the delimiter
}

// Writes one frame into out, which must hold max_frame_size(data.size()) bytes, and returns its length.
inline auto encode_frame(FrameType type, std::string_view data, char* out) -> std::size_t {
  const char type_byte = static_cast<char>(type);
  const std::uint16_t crc = crc16(data, crc16({&type_byte, 1}));
  const char trailer[2] = {static_cast<char>(crc & 0xFF), static_cast<char>(crc >> 8)};

  std::size_t code_at = 0;  // where the length of the current run goes
  std::size_t size = 1;
  std::uint8_t code = 1;
  const auto put = [&](char c) {
    if (c != 0) {
      out[size++] = c;
      ++code;
    }
    if (c == 0 || code == 0xFF) {
      out[code_at] = static_cast<char>(code);
      code_at = size++;
      code = 1;
    }
  };

  put(type_byte);
  for (const char c : data) put(c);
  put(trailer[0]);
  put(trailer[1]);
  out[code_at] = static_cast<char>(code);
  out[size++] = 0;
  return size;
}

}  // namespace sb::logger::wire

#endif  // SB_LOGGER_WIRE_FRAME_HPP
