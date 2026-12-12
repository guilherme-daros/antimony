#ifndef SB_LOGGER_WIRE_FORMAT_HPP
#define SB_LOGGER_WIRE_FORMAT_HPP

// The layout of binary records, shared by the device and the host tools. It must stay usable without an operating
// system.
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace sb::logger::wire {

enum class ArgType : uint8_t {
  String = 0x01,
  Bool = 0x02,
  Char = 0x03,
  Int8 = 0x04,
  Int16 = 0x05,
  Int32 = 0x06,
  Int64 = 0x07,
  UInt8 = 0x08,
  UInt16 = 0x09,
  UInt32 = 0x0A,
  UInt64 = 0x0B,
  Float = 0x0C,
  Double = 0x0D,
  Pointer = 0x0E,
  DeferredStr = 0x0F,
  Truncated = 0x10,  // the record was full; nothing follows
};

#pragma pack(push, 1)
struct MetadataEntry {
  char domain[32]{};
  char level[8]{};
  char file[64]{};
  uint32_t line{0};

  constexpr MetadataEntry() = default;

  constexpr MetadataEntry(std::string_view dom, std::string_view lvl, std::string_view file_path, uint32_t l)
      : line(l) {
    for (size_t i = 0; i < dom.size() && i < sizeof(domain) - 1; ++i) domain[i] = dom[i];
    for (size_t i = 0; i < lvl.size() && i < sizeof(level) - 1; ++i) level[i] = lvl[i];

    size_t sep_pos = 0;
    for (size_t i = 0; i < file_path.size(); ++i) {
      if (file_path[i] == '/' || file_path[i] == '\\') sep_pos = i + 1;
    }
    std::string_view fn = file_path.substr(sep_pos);
    for (size_t i = 0; i < fn.size() && i < sizeof(file) - 1; ++i) file[i] = fn[i];
  }
};

struct PacketHeader {
  uint32_t log_id;
  uint16_t payload_len;
};
#pragma pack(pop)

}  // namespace sb::logger::wire

#endif  // SB_LOGGER_WIRE_FORMAT_HPP
