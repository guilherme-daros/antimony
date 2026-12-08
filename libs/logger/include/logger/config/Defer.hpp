#ifndef SB_LOGGER_CONFIG_DEFER_HPP
#define SB_LOGGER_CONFIG_DEFER_HPP

#include <cstdint>
#include <cstring>
#include <iomanip>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>

#include "logger/Level.hpp"
#include "types/StringLiteral.hpp"

#if defined(__linux__) || defined(__ELF__)
#define SB_DEFMT_SECTION __attribute__((section("sb_defmt"), used, aligned(1)))
#define SB_DEFMT_STR_SECTION __attribute__((section("sb_defmt_str"), used, aligned(1)))
#else
#define SB_DEFMT_SECTION
#define SB_DEFMT_STR_SECTION
#endif

namespace sb::logger::config {

struct Defer {};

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
};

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

namespace detail {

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

}  // namespace detail

}  // namespace sb::logger::config

extern "C" const sb::logger::config::MetadataEntry __start_sb_defmt[] __attribute__((weak));
extern "C" const sb::logger::config::MetadataEntry __stop_sb_defmt[] __attribute__((weak));
extern "C" const char __start_sb_defmt_str[] __attribute__((weak));
extern "C" const char __stop_sb_defmt_str[] __attribute__((weak));

namespace sb::logger::config::detail {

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

inline auto decode_payload(std::string_view payload, std::string_view str_table = {}) -> std::string {
  std::ostringstream out;
  size_t offset = 0;

  auto read_val = [&]<typename T>(T& dst) -> bool {
    if (offset + sizeof(T) > payload.size()) {
      return false;
    }
    std::memcpy(&dst, payload.data() + offset, sizeof(T));
    offset += sizeof(T);
    return true;
  };

  while (offset < payload.size()) {
    const auto tag = static_cast<ArgType>(static_cast<uint8_t>(payload[offset++]));
    switch (tag) {
      case ArgType::String: {
        uint16_t len = 0;
        if (!read_val(len) || offset + len > payload.size()) {
          out << "<truncated string>";
          return out.str();
        }
        out.write(payload.data() + offset, static_cast<std::streamsize>(len));
        offset += len;
        break;
      }
      case ArgType::Bool: {
        uint8_t v = 0;
        if (!read_val(v)) {
          out << "<truncated bool>";
          return out.str();
        }
        out << (v != 0 ? "true" : "false");
        break;
      }
      case ArgType::Char: {
        char v = 0;
        if (!read_val(v)) {
          out << "<truncated char>";
          return out.str();
        }
        out << v;
        break;
      }
      case ArgType::Int8: {
        int8_t v = 0;
        if (!read_val(v)) {
          out << "<truncated i8>";
          return out.str();
        }
        out << static_cast<int>(v);
        break;
      }
      case ArgType::Int16: {
        int16_t v = 0;
        if (!read_val(v)) {
          out << "<truncated i16>";
          return out.str();
        }
        out << v;
        break;
      }
      case ArgType::Int32: {
        int32_t v = 0;
        if (!read_val(v)) {
          out << "<truncated i32>";
          return out.str();
        }
        out << v;
        break;
      }
      case ArgType::Int64: {
        int64_t v = 0;
        if (!read_val(v)) {
          out << "<truncated i64>";
          return out.str();
        }
        out << v;
        break;
      }
      case ArgType::UInt8: {
        uint8_t v = 0;
        if (!read_val(v)) {
          out << "<truncated u8>";
          return out.str();
        }
        out << static_cast<unsigned>(v);
        break;
      }
      case ArgType::UInt16: {
        uint16_t v = 0;
        if (!read_val(v)) {
          out << "<truncated u16>";
          return out.str();
        }
        out << v;
        break;
      }
      case ArgType::UInt32: {
        uint32_t v = 0;
        if (!read_val(v)) {
          out << "<truncated u32>";
          return out.str();
        }
        out << v;
        break;
      }
      case ArgType::UInt64: {
        uint64_t v = 0;
        if (!read_val(v)) {
          out << "<truncated u64>";
          return out.str();
        }
        out << v;
        break;
      }
      case ArgType::Float: {
        float v = 0;
        if (!read_val(v)) {
          out << "<truncated f32>";
          return out.str();
        }
        out << v;
        break;
      }
      case ArgType::Double: {
        double v = 0;
        if (!read_val(v)) {
          out << "<truncated f64>";
          return out.str();
        }
        out << v;
        break;
      }
      case ArgType::Pointer: {
        uint64_t v = 0;
        if (!read_val(v)) {
          out << "<truncated ptr>";
          return out.str();
        }
        out << "0x" << std::hex << v << std::dec;
        break;
      }
      case ArgType::DeferredStr: {
        uint32_t str_id = 0;
        if (!read_val(str_id)) {
          out << "<truncated deferred_str>";
          return out.str();
        }
        if (str_id < str_table.size()) {
          const auto rest = str_table.substr(str_id);
          const auto end = rest.find('\0');
          out << (end == std::string_view::npos ? rest : rest.substr(0, end));
        } else {
          out << "<unknown str 0x" << std::hex << str_id << std::dec << ">";
        }
        break;
      }
      default:
        out << "<unknown tag 0x" << std::hex << static_cast<unsigned>(tag) << std::dec << ">";
        return out.str();
    }
  }

  return out.str();
}

}  // namespace sb::logger::config::detail

namespace sb::logger::literals {

template <types::StringLiteral S>
consteval auto operator""_d() -> config::DeferredString<S> {
  return {};
}

}  // namespace sb::logger::literals

#endif  // SB_LOGGER_CONFIG_DEFER_HPP
