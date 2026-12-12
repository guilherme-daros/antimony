#ifndef SB_LOGGER_ENCODE_BINARY_HPP
#define SB_LOGGER_ENCODE_BINARY_HPP

// Turns arguments and call sites into binary records. No decoding happens on the device.
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

#include "logger/Config.hpp"
#include "logger/Level.hpp"
#include "logger/Record.hpp"
#include "logger/wire/Format.hpp"
#include "types/StringLiteral.hpp"

#if SB_LOGGER_OS
#include <ios>
#include <ostream>
#endif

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

#if SB_LOGGER_OS
template <types::StringLiteral S>
inline auto operator<<(std::ostream& os, DeferredString<S>) -> std::ostream& {
  return os.write(S.data, static_cast<std::streamsize>(S.size()));
}
#endif

template <types::StringLiteral S>
struct DeferredStringStorage {
  static auto data_ptr() noexcept -> const char* {
    SB_DEFMT_STR_SECTION static constexpr types::StringLiteral<sizeof(S.data)> entry = S;
    return entry.data;
  }
};

template <types::StringLiteral domain, Level level, uint8_t flags>
struct LogMetadata {
  static auto entry_ptr() noexcept -> const MetadataEntry* {
    SB_DEFMT_SECTION static constexpr MetadataEntry entry{domain.view(), to_string(level), flags};
    return &entry;
  }
};

// Arguments are written whole or not at all, except strings, which are cut to fit. One byte is always kept free for
// the Truncated tag that finish() adds.
inline auto fits(const RecordBuffer& record, std::size_t bytes) -> bool {
  return !record.truncated() && bytes + 1 <= record.room();
}

template <typename T>
inline void write_value(RecordBuffer& record, ArgType tag, const T& value) {
  if (!fits(record, 1 + sizeof(T))) {
    record.mark_truncated();
    return;
  }
  record.append(static_cast<char>(tag));
  const T wire_value = wire::little_endian(value);
  record.append(std::string_view{reinterpret_cast<const char*>(&wire_value), sizeof(T)});
}

inline void write_string(RecordBuffer& record, std::string_view text) {
  constexpr std::size_t header = 1 + sizeof(uint16_t);
  if (!fits(record, header)) {
    record.mark_truncated();
    return;
  }
  const std::size_t room = record.room() - header - 1;
  const bool cut = text.size() > room;
  const auto length = static_cast<uint16_t>(cut ? room : text.size());
  record.append(static_cast<char>(ArgType::String));
  const uint16_t wire_length = wire::little_endian(length);
  record.append(std::string_view{reinterpret_cast<const char*>(&wire_length), sizeof(wire_length)});
  record.append(text.substr(0, length));
  if (cut) {
    record.mark_truncated();
  }
}

}  // namespace sb::logger::encode

extern "C" const sb::logger::wire::MetadataEntry __start_sb_defmt[] __attribute__((weak));
extern "C" const sb::logger::wire::MetadataEntry __stop_sb_defmt[] __attribute__((weak));
extern "C" const char __start_sb_defmt_str[] __attribute__((weak));
extern "C" const char __stop_sb_defmt_str[] __attribute__((weak));

namespace sb::logger::encode {

template <types::StringLiteral S>
inline auto string_id() -> uint32_t {
  return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(DeferredStringStorage<S>::data_ptr()) -
                               reinterpret_cast<uintptr_t>(__start_sb_defmt_str));
}

// Text is the stream that renders types the wire format has no tag for, and Scratch bounds that text.
template <typename Text, std::size_t Scratch, typename T>
inline void serialize_arg(RecordBuffer& record, const T& val) {
  using Decayed = std::decay_t<T>;

  if constexpr (requires { []<types::StringLiteral S>(DeferredString<S>*) {}(static_cast<Decayed*>(nullptr)); }) {
    []<types::StringLiteral S>(RecordBuffer& out, DeferredString<S>) {
      write_value(out, ArgType::DeferredStr, string_id<S>());
    }(record, val);
  } else if constexpr (std::is_same_v<Decayed, bool>) {
    write_value(record, ArgType::Bool, static_cast<uint8_t>(val ? 1 : 0));
  } else if constexpr (std::is_same_v<Decayed, char>) {
    write_value(record, ArgType::Char, val);
  } else if constexpr (std::is_same_v<Decayed, const char*> || std::is_same_v<Decayed, char*>) {
    write_string(record, val ? std::string_view(val) : std::string_view("(null)"));
  } else if constexpr (std::is_convertible_v<T, std::string_view>) {
    write_string(record, std::string_view(val));
  } else if constexpr (std::is_same_v<Decayed, float>) {
    write_value(record, ArgType::Float, val);
  } else if constexpr (std::is_floating_point_v<Decayed>) {
    write_value(record, ArgType::Double, static_cast<double>(val));
  } else if constexpr (std::is_integral_v<Decayed> && std::is_signed_v<Decayed>) {
    if constexpr (sizeof(Decayed) == 1) {
      write_value(record, ArgType::Int8, static_cast<int8_t>(val));
    } else if constexpr (sizeof(Decayed) == 2) {
      write_value(record, ArgType::Int16, static_cast<int16_t>(val));
    } else if constexpr (sizeof(Decayed) == 4) {
      write_value(record, ArgType::Int32, static_cast<int32_t>(val));
    } else {
      write_value(record, ArgType::Int64, static_cast<int64_t>(val));
    }
  } else if constexpr (std::is_integral_v<Decayed>) {
    if constexpr (sizeof(Decayed) == 1) {
      write_value(record, ArgType::UInt8, static_cast<uint8_t>(val));
    } else if constexpr (sizeof(Decayed) == 2) {
      write_value(record, ArgType::UInt16, static_cast<uint16_t>(val));
    } else if constexpr (sizeof(Decayed) == 4) {
      write_value(record, ArgType::UInt32, static_cast<uint32_t>(val));
    } else {
      write_value(record, ArgType::UInt64, static_cast<uint64_t>(val));
    }
  } else if constexpr (std::is_pointer_v<Decayed>) {
    write_value(record, ArgType::Pointer, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(val)));
  } else {
    Record<Scratch> rendered;
    Text text{rendered};
    text.put(val);
    write_string(record, rendered.view());
    if (rendered.truncated()) {
      record.mark_truncated();
    }
  }
}

// The position of a call site's metadata within its section. The section may start at address 0.
inline auto log_id(const MetadataEntry* entry) -> uint32_t {
  return static_cast<uint32_t>(
      (reinterpret_cast<uintptr_t>(entry) - reinterpret_cast<uintptr_t>(__start_sb_defmt)) / sizeof(MetadataEntry));
}

// The milliseconds that a timestamped record starts with.
inline void write_timestamp(RecordBuffer& record, uint32_t ms) {
  const uint32_t wire_ms = wire::little_endian(ms);
  record.append(std::string_view{reinterpret_cast<const char*>(&wire_ms), sizeof(wire_ms)});
}

#if SB_LOGGER_OS
// std::hex, std::dec and std::oct change how the integers after them are shown. Other manipulators have no effect.
inline void write_base(RecordBuffer& record, std::ios_base& (*manipulator)(std::ios_base&)) {
  std::ios probe{nullptr};
  probe.unsetf(std::ios_base::basefield);
  manipulator(probe);
  const auto base = probe.flags() & std::ios_base::basefield;
  if (base == std::ios_base::hex) {
    write_value(record, ArgType::Base, uint8_t{16});
  } else if (base == std::ios_base::oct) {
    write_value(record, ArgType::Base, uint8_t{8});
  } else if (base == std::ios_base::dec) {
    write_value(record, ArgType::Base, uint8_t{10});
  }
}
#endif

// A record starts with space for the header, which is filled in once the arguments are known.
inline void begin_packet(RecordBuffer& record) {
  constexpr char empty[sizeof(PacketHeader)] = {};
  record.append(std::string_view{empty, sizeof(empty)});
}

inline void finish_packet(RecordBuffer& record, uint32_t id, uint32_t file_hash, uint32_t line) {
  if (record.truncated()) {
    const char tag = static_cast<char>(ArgType::Truncated);
    record.overwrite_end({&tag, 1});
  }
  const PacketHeader header{wire::little_endian(id), wire::little_endian(file_hash), wire::little_endian(line),
                            wire::little_endian(static_cast<uint16_t>(record.size() - sizeof(PacketHeader)))};
  std::memcpy(record.data(), &header, sizeof(header));
}

}  // namespace sb::logger::encode

namespace sb::logger::literals {

template <types::StringLiteral S>
consteval auto operator""_d() -> encode::DeferredString<S> {
  return {};
}

}  // namespace sb::logger::literals

#endif  // SB_LOGGER_ENCODE_BINARY_HPP
