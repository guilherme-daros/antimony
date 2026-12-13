#ifndef SB_LOGGER_TOOLS_DECODE_HPP
#define SB_LOGGER_TOOLS_DECODE_HPP

// Host only: turns the arguments of a binary record back into text.
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>

#include "logger/wire/Format.hpp"
#include "logger/wire/Frame.hpp"

namespace sb::logger::tools {

using wire::ArgType;

inline auto decode_payload(std::string_view payload, std::string_view str_table = {}) -> std::string {
  std::ostringstream out;
  size_t offset = 0;

  auto read_val = [&]<typename T>(T& dst) -> bool {
    if (offset + sizeof(T) > payload.size()) {
      return false;
    }
    std::memcpy(&dst, payload.data() + offset, sizeof(T));
    dst = wire::little_endian(dst);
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
      case ArgType::Base: {
        uint8_t base = 0;
        if (!read_val(base)) {
          out << "<truncated base>";
          return out.str();
        }
        out << std::setbase(base);
        break;
      }
      case ArgType::Truncated: {
        out << "<truncated>";
        break;
      }
      default:
        out << "<unknown tag 0x" << std::hex << static_cast<unsigned>(tag) << std::dec << ">";
        return out.str();
    }
  }

  return out.str();
}

struct Frame {
  wire::FrameType type;
  std::string data;
};

// Takes the bytes between two zero delimiters. Empty when they are not a whole, undamaged frame.
inline auto decode_frame(std::string_view encoded) -> std::optional<Frame> {
  std::string body;
  for (size_t at = 0; at < encoded.size();) {
    const auto code = static_cast<uint8_t>(encoded[at]);
    if (code == 0 || at + code > encoded.size()) {
      return std::nullopt;
    }
    body.append(encoded.substr(at + 1, code - 1));
    at += code;
    if (code != 0xFF && at < encoded.size()) {
      body.push_back('\0');
    }
  }
  if (body.size() < 3) {
    return std::nullopt;
  }
  const std::string_view checked{body.data(), body.size() - 2};
  const auto stored = static_cast<uint16_t>(static_cast<uint8_t>(body[body.size() - 2]) |
                                            static_cast<uint8_t>(body[body.size() - 1]) << 8);
  if (wire::crc16(checked) != stored) {
    return std::nullopt;
  }
  return Frame{static_cast<wire::FrameType>(checked[0]), std::string{checked.substr(1)}};
}

}  // namespace sb::logger::tools

#endif  // SB_LOGGER_TOOLS_DECODE_HPP
