#ifndef SB_META_TYPEBRIDGE_HPP
#define SB_META_TYPEBRIDGE_HPP

#include "Meta.hpp"

#include <cstddef>
#include <optional>
#include <tuple>
#include <utility>

namespace sb::meta {

template <typename Enum, typename Tuple>
concept IsSynced = requires {
  { static_cast<std::size_t>(Enum::Count) } -> std::same_as<std::size_t>;
} && static_cast<std::size_t>(Enum::Count) == std::tuple_size_v<Tuple>;

template <typename Enum, typename Tuple>
struct TypeBridge {
  static_assert(IsSynced<Enum, Tuple>, "TypeBridge needs one type for each enumerator before Count");

  using Variant = typename to_variant<Tuple>::type;

  static auto to_enum(const Variant& v) -> Enum { return static_cast<Enum>(v.index()); }

  // Empty if no type stands for the tag.
  static auto from_enum(Enum tag) -> std::optional<Variant> {
    return find_in_tuple(tag, std::make_index_sequence<std::tuple_size_v<Tuple>>{});
  }

 private:
  template <std::size_t... Is>
  static auto find_in_tuple(Enum tag, std::index_sequence<Is...>) -> std::optional<Variant> {
    std::optional<Variant> result;
    (void)((static_cast<std::size_t>(tag) == Is ? (result.emplace(std::in_place_index<Is>), true) : false) || ...);
    return result;
  }
};
}  // namespace sb

#endif  // SB_META_TYPEBRIDGE_HPP
