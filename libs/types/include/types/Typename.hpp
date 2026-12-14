#ifndef SB_TYPES_TYPENAME_HPP
#define SB_TYPES_TYPENAME_HPP

#include <cstddef>
#include <source_location>
#include <string_view>
#include <utility>

#include "StringLiteral.hpp"

namespace sb::types {

template <typename T>
class Typename {
  // The ';' or ']' that ends the type's name, passing over the brackets of array types.
  static consteval auto name_end(std::string_view name, std::size_t pos) -> std::size_t {
    for (int depth = 0; pos < name.size(); ++pos) {
      if (name[pos] == '[') {
        ++depth;
      } else if (name[pos] == ']') {
        if (depth == 0) break;
        --depth;
      } else if (name[pos] == ';' && depth == 0) {
        break;
      }
    }
    return pos;
  }

  static consteval auto extract_sv() -> std::string_view {
    std::string_view name{std::source_location::current().function_name()};

    constexpr std::string_view gcc_prefix = "[with T = ";
    if (auto pos = name.find(gcc_prefix); pos != std::string_view::npos) {
      pos += gcc_prefix.size();
      auto end = name_end(name, pos);
      return name.substr(pos, end - pos);
    }

    constexpr std::string_view clang_prefix = "[T = ";
    if (auto pos = name.find(clang_prefix); pos != std::string_view::npos) {
      pos += clang_prefix.size();
      auto end = name_end(name, pos);
      return name.substr(pos, end - pos);
    }

    auto pos = name.find('<');
    if (pos == std::string_view::npos) return std::string_view{};
    auto end = name.find('>', pos);
    if (end == std::string_view::npos) return std::string_view{};

    return name.substr(pos + 1, end - pos - 1);
  }

 public:
  static consteval auto get() {
    constexpr auto type_sv = extract_sv();
    if constexpr (type_sv.empty()) {
      return StringLiteral("");
    } else {
      return detail::make_string_literal_from_sv(type_sv, std::make_index_sequence<type_sv.size()>{});
    }
  }

  static consteval auto get_sv() -> std::string_view { return extract_sv(); }
};

}  // namespace sb::types

#endif  // SB_TYPES_TYPENAME_HPP
