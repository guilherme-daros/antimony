#ifndef SB_LOGGER_ENCODE_TEXT_WRITER_HPP
#define SB_LOGGER_ENCODE_TEXT_WRITER_HPP

// Formats values into a record without iostream. Platforms that have no TextStream of their own use this. To log your
// own type, declare `auto operator<<(sb::logger::TextWriter&, const T&) -> sb::logger::TextWriter&` beside it.
#include <charconv>
#include <concepts>
#include <cstdint>
#include <string_view>
#include <type_traits>

#include "logger/Record.hpp"

namespace sb::logger {

class TextWriter {
 public:
  explicit TextWriter(RecordBuffer& record) : record_(record) {}

  template <typename T>
  void put(const T& value) {
    *this << value;
  }

  auto record() -> RecordBuffer& { return record_; }

 private:
  RecordBuffer& record_;
};

inline auto operator<<(TextWriter& out, std::string_view text) -> TextWriter& {
  out.record().append(text);
  return out;
}

inline auto operator<<(TextWriter& out, const char* text) -> TextWriter& {
  return out << std::string_view{text != nullptr ? text : "(null)"};
}

template <typename T>
  requires std::is_arithmetic_v<T>
auto operator<<(TextWriter& out, T value) -> TextWriter& {
  char digits[32];
  if constexpr (std::same_as<T, char> || std::same_as<T, signed char> || std::same_as<T, unsigned char>) {
    out.record().append(static_cast<char>(value));
  } else if constexpr (std::same_as<T, bool>) {
    out.record().append(value ? '1' : '0');
  } else if constexpr (std::is_floating_point_v<T>) {
    const auto result = std::to_chars(digits, digits + sizeof(digits), static_cast<double>(value),
                                      std::chars_format::general, 6);  // as iostream prints by default
    out.record().append(std::string_view{digits, result.ptr});
  } else {
    const auto result = std::to_chars(digits, digits + sizeof(digits), value);
    out.record().append(std::string_view{digits, result.ptr});
  }
  return out;
}

template <typename T>
  requires(!std::same_as<std::remove_cv_t<T>, char>)
auto operator<<(TextWriter& out, T* pointer) -> TextWriter& {
  char digits[20] = {'0', 'x'};
  const auto result =
      std::to_chars(digits + 2, digits + sizeof(digits), reinterpret_cast<std::uintptr_t>(pointer), 16);
  out.record().append(std::string_view{digits, result.ptr});
  return out;
}

template <typename T>
  requires(std::is_enum_v<T> && std::is_convertible_v<T, int>)
auto operator<<(TextWriter& out, T value) -> TextWriter& {
  return out << static_cast<int>(value);
}

}  // namespace sb::logger

#endif  // SB_LOGGER_ENCODE_TEXT_WRITER_HPP
