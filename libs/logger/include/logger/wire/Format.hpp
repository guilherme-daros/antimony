#ifndef SB_LOGGER_WIRE_FORMAT_HPP
#define SB_LOGGER_WIRE_FORMAT_HPP

// The layout of binary records, shared by the device and the host tools. It must stay usable without an operating
// system.
#include <array>
#include <bit>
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
  Base = 0x11,       // the base, 8, 10 or 16, of the integers that follow
};

// Set in MetadataEntry::flags when the payload starts with a 32-bit uptime in milliseconds.
inline constexpr std::uint8_t kHasTimestamp = 0x01;

#pragma pack(push, 1)
// What a domain and level have in common. It stays in the ELF file and is never sent.
struct MetadataEntry {
  char domain[32]{};
  char level[8]{};
  std::uint8_t flags{0};

  constexpr MetadataEntry() = default;

  constexpr MetadataEntry(std::string_view dom, std::string_view lvl, std::uint8_t entry_flags) : flags(entry_flags) {
    for (std::size_t i = 0; i < dom.size() && i < sizeof(domain) - 1; ++i) domain[i] = dom[i];
    for (std::size_t i = 0; i < lvl.size() && i < sizeof(level) - 1; ++i) level[i] = lvl[i];
  }
};

// Precedes each record's payload. Every integer on the wire is little-endian.
struct PacketHeader {
  std::uint32_t log_id;
  std::uint32_t file_hash;
  std::uint32_t line;
  std::uint16_t payload_len;
};
#pragma pack(pop)

// Converts between the wire's byte order and this machine's; the same operation in both directions.
template <typename T>
constexpr auto little_endian(T value) -> T {
  if constexpr (std::endian::native == std::endian::little || sizeof(T) == 1) {
    return value;
  } else {
    auto bytes = std::bit_cast<std::array<std::byte, sizeof(T)>>(value);
    for (std::size_t i = 0; i < sizeof(T) / 2; ++i) {
      const auto other = bytes[sizeof(T) - 1 - i];
      bytes[sizeof(T) - 1 - i] = bytes[i];
      bytes[i] = other;
    }
    return std::bit_cast<T>(bytes);
  }
}

// FNV-1a of the file name without its directories. The host computes the same over the sources.
constexpr auto file_hash(std::string_view path) -> std::uint32_t {
  const auto slash = path.find_last_of("/\\");
  const auto name = slash == std::string_view::npos ? path : path.substr(slash + 1);
  std::uint32_t hash = 2166136261U;
  for (const char c : name) {
    hash = (hash ^ static_cast<unsigned char>(c)) * 16777619U;
  }
  return hash;
}

}  // namespace sb::logger::wire

#endif  // SB_LOGGER_WIRE_FORMAT_HPP
