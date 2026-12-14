#ifndef SB_TYPES_ENUM_STR_HPP
#define SB_TYPES_ENUM_STR_HPP

#include <source_location>
#include <string_view>
#include <utility>

#include "StringLiteral.hpp"

namespace sb::types {

template <auto EnumValue>
class EnumStr {
  static consteval auto get_full_sv() -> std::string_view {
    std::string_view name{std::source_location::current().function_name()};
    auto pos = name.find(" = ");
    if (pos == std::string_view::npos) {
      return std::string_view{};
    }
    pos += 3;
    auto end = name.find_first_of(";]", pos);
    if (end == std::string_view::npos) {
      return name.substr(pos);
    }
    return name.substr(pos, end - pos);
  }

  static consteval auto get_sv() -> std::string_view {
    auto name = get_full_sv();
    if (auto sep = name.rfind("::"); sep != std::string_view::npos) {
      name = name.substr(sep + 2);
    }
    // A value with no enumerator is spelled as a cast, like "(Color)7".
    if (name.find(')') != std::string_view::npos) return std::string_view{};
    return name;
  }

 public:
  static consteval auto get() {
    constexpr auto sv = get_sv();
    if constexpr (sv.empty()) {
      return StringLiteral("");
    } else {
      return detail::make_string_literal_from_sv(sv, std::make_index_sequence<sv.size()>{});
    }
  }

  static consteval auto get_full() {
    constexpr auto sv = get_full_sv();
    if constexpr (sv.empty()) {
      return StringLiteral("");
    } else {
      return detail::make_string_literal_from_sv(sv, std::make_index_sequence<sv.size()>{});
    }
  }
};

}  // namespace sb::types

#endif  // SB_TYPES_ENUM_STR_HPP
