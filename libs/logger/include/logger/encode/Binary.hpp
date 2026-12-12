#ifndef SB_LOGGER_ENCODE_BINARY_HPP
#define SB_LOGGER_ENCODE_BINARY_HPP

// Turns arguments and call sites into binary records. No decoding happens on the device.
#include <cstdint>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>

#include "logger/Level.hpp"
#include "logger/wire/Format.hpp"
#include "types/StringLiteral.hpp"

#if defined(__linux__) || defined(__ELF__)
#define SB_DEFMT_SECTION __attribute__((section("sb_defmt"), used, aligned(1)))
#define SB_DEFMT_STR_SECTION __attribute__((section("sb_defmt_str"), used, aligned(1)))
#else
#define SB_DEFMT_SECTION
#define SB_DEFMT_STR_SECTION
#endif

namespace sb::logger::encode {

using wire::ArgType;
using wire::MetadataEntry;
using wire::PacketHeader;

template <types::StringLiteral S>
struct DeferredString {
  static constexpr auto value = S;
};

template <types::StringLiteral S>
inline auto operator<<(std::ostream& os, DeferredString<S>) -> std::ostream& {
  return os.write(S.data, static_cast<std::streamsize>(S.size()));
}

template <types::StringLiteral S>
struct DeferredStringStorage {
  static auto data_ptr() noexcept -> const char* {
    SB_DEFMT_STR_SECTION static constexpr types::StringLiteral<sizeof(S.data)> entry = S;
    return entry.data;
  }
};

template <types::StringLiteral domain, Level level, types::StringLiteral file, uint32_t line>
struct LogMetadata {
  static auto entry_ptr() noexcept -> const MetadataEntry* {
    SB_DEFMT_SECTION static constexpr MetadataEntry entry{
        domain.data,
        to_string(level),
        file.data,
        line
    };
    return &entry;
  }
};

inline void write_tag(std::ostream& os, ArgType tag) {
  const auto raw = static_cast<char>(tag);
  os.write(&raw, 1);
}

inline void write_string(std::ostream& os, std::string_view sv) {
  write_tag(os, ArgType::String);
  const auto len = static_cast<uint16_t>(sv.size());
  os.write(reinterpret_cast<const char*>(&len), sizeof(len));
  os.write(sv.data(), static_cast<std::streamsize>(len));
}

template <typename T>
inline void serialize_arg(std::ostream& os, const T& val);

}  // namespace sb::logger::encode

extern "C" const sb::logger::wire::MetadataEntry __start_sb_defmt[] __attribute__((weak));
extern "C" const sb::logger::wire::MetadataEntry __stop_sb_defmt[] __attribute__((weak));
extern "C" const char __start_sb_defmt_str[] __attribute__((weak));
extern "C" const char __stop_sb_defmt_str[] __attribute__((weak));

namespace sb::logger::encode {

template <types::StringLiteral S>
inline void serialize_arg(std::ostream& os, DeferredString<S>) {
  write_tag(os, ArgType::DeferredStr);
  const auto start_addr = reinterpret_cast<uintptr_t>(__start_sb_defmt_str);
  const uint32_t str_id =
      (start_addr != 0)
          ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(DeferredStringStorage<S>::data_ptr()) - start_addr)
          : 0;
  os.write(reinterpret_cast<const char*>(&str_id), sizeof(str_id));
}

template <typename T>
inline void serialize_arg(std::ostream& os, const T& val) {
  using Decayed = std::decay_t<T>;

  if constexpr (std::is_same_v<Decayed, bool>) {
    write_tag(os, ArgType::Bool);
    const uint8_t b = val ? 1 : 0;
    os.write(reinterpret_cast<const char*>(&b), sizeof(b));
  } else if constexpr (std::is_same_v<Decayed, char>) {
    write_tag(os, ArgType::Char);
    os.write(&val, sizeof(char));
  } else if constexpr (std::is_same_v<Decayed, const char*> || std::is_same_v<Decayed, char*>) {
    write_string(os, val ? std::string_view(val) : std::string_view("(null)"));
  } else if constexpr (std::is_convertible_v<T, std::string_view>) {
    write_string(os, std::string_view(val));
  } else if constexpr (std::is_floating_point_v<Decayed>) {
    if constexpr (std::is_same_v<Decayed, float>) {
      write_tag(os, ArgType::Float);
      os.write(reinterpret_cast<const char*>(&val), sizeof(float));
    } else {
      write_tag(os, ArgType::Double);
      const auto d = static_cast<double>(val);
      os.write(reinterpret_cast<const char*>(&d), sizeof(double));
    }
  } else if constexpr (std::is_integral_v<Decayed>) {
    if constexpr (std::is_signed_v<Decayed>) {
      if constexpr (sizeof(Decayed) == 1) {
        write_tag(os, ArgType::Int8);
        const auto v = static_cast<int8_t>(val);
        os.write(reinterpret_cast<const char*>(&v), sizeof(v));
      } else if constexpr (sizeof(Decayed) == 2) {
        write_tag(os, ArgType::Int16);
        const auto v = static_cast<int16_t>(val);
        os.write(reinterpret_cast<const char*>(&v), sizeof(v));
      } else if constexpr (sizeof(Decayed) == 4) {
        write_tag(os, ArgType::Int32);
        const auto v = static_cast<int32_t>(val);
        os.write(reinterpret_cast<const char*>(&v), sizeof(v));
      } else {
        write_tag(os, ArgType::Int64);
        const auto v = static_cast<int64_t>(val);
        os.write(reinterpret_cast<const char*>(&v), sizeof(v));
      }
    } else {
      if constexpr (sizeof(Decayed) == 1) {
        write_tag(os, ArgType::UInt8);
        const auto v = static_cast<uint8_t>(val);
        os.write(reinterpret_cast<const char*>(&v), sizeof(v));
      } else if constexpr (sizeof(Decayed) == 2) {
        write_tag(os, ArgType::UInt16);
        const auto v = static_cast<uint16_t>(val);
        os.write(reinterpret_cast<const char*>(&v), sizeof(v));
      } else if constexpr (sizeof(Decayed) == 4) {
        write_tag(os, ArgType::UInt32);
        const auto v = static_cast<uint32_t>(val);
        os.write(reinterpret_cast<const char*>(&v), sizeof(v));
      } else {
        write_tag(os, ArgType::UInt64);
        const auto v = static_cast<uint64_t>(val);
        os.write(reinterpret_cast<const char*>(&v), sizeof(v));
      }
    }
  } else if constexpr (std::is_pointer_v<Decayed>) {
    write_tag(os, ArgType::Pointer);
    const auto addr = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(val));
    os.write(reinterpret_cast<const char*>(&addr), sizeof(addr));
  } else {
    std::ostringstream oss;
    oss << val;
    write_string(os, oss.str());
  }
}

// The position of a call site's metadata within its section.
inline auto log_id(const MetadataEntry* entry) -> uint32_t {
  const auto start = reinterpret_cast<uintptr_t>(__start_sb_defmt);
  return (start != 0)
             ? static_cast<uint32_t>((reinterpret_cast<uintptr_t>(entry) - start) / sizeof(MetadataEntry))
             : 0;
}

inline auto make_packet(uint32_t id, std::string_view payload) -> std::string {
  const PacketHeader packet_header{id, static_cast<uint16_t>(payload.size())};
  std::string packet(reinterpret_cast<const char*>(&packet_header), sizeof(packet_header));
  packet.append(payload);
  return packet;
}

}  // namespace sb::logger::encode

namespace sb::logger::literals {

template <types::StringLiteral S>
consteval auto operator""_d() -> encode::DeferredString<S> {
  return {};
}

}  // namespace sb::logger::literals

#endif  // SB_LOGGER_ENCODE_BINARY_HPP
