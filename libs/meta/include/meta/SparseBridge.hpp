#ifndef SB_META_SPARSEBRIDGE_HPP
#define SB_META_SPARSEBRIDGE_HPP

#include "Meta.hpp"

#include <cstddef>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

namespace sb::meta {
template <typename MappingsTuple>
struct SparseBridge {
  using Variant = typename mappings_to_variant<MappingsTuple>::type;
  using EnumType = std::remove_cv_t<decltype(std::tuple_element_t<0, MappingsTuple>::value)>;

  template <typename T, std::size_t I = 0>
  static constexpr auto index_of_type() -> std::size_t {
    if constexpr (I >= std::tuple_size_v<MappingsTuple>)
      return std::variant_npos;
    else if constexpr (std::is_same_v<std::remove_cvref_t<T>, typename std::tuple_element_t<I, MappingsTuple>::type>)
      return I;
    else
      return index_of_type<T, I + 1>();
  }

  template <class T, class... Args>
  static auto make(Args&&... args) -> Variant {
    constexpr std::size_t I = index_of_type<T>();
    static_assert(I != std::variant_npos, "SparseBridge::make: T is not a mapped payload type");
    return Variant(std::in_place_index<I>, std::forward<Args>(args)...);
  }

  static auto to_enum(const Variant& v) -> EnumType {
    return []<std::size_t... Is>(const Variant& var, std::index_sequence<Is...>) -> EnumType {
      EnumType result{};
      (void)((var.index() == Is ? (result = static_cast<EnumType>(std::tuple_element_t<Is, MappingsTuple>::value), true)
                          : false) ||
       ...);
      return result;
    }(v, std::make_index_sequence<std::tuple_size_v<MappingsTuple>>{});
  }

  // Empty if the tag is not mapped.
  static auto from_enum(EnumType tag) -> std::optional<Variant> {
    std::optional<Variant> result;
    [&]<std::size_t... Is>(std::index_sequence<Is...>) {
      (void)((static_cast<EnumType>(std::tuple_element_t<Is, MappingsTuple>::value) == tag
            ? (result.emplace(std::in_place_index<Is>), true)
            : false) ||
       ...);
    }(std::make_index_sequence<std::tuple_size_v<MappingsTuple>>{});
    return result;
  }
};

#define BridgeImpl(Mappings, Enum)                                              \
  using Bridge = SparseBridge<Mappings>;                                        \
  using Variant = Bridge::Variant;                                              \
  inline auto from_enum(Enum tag) { return Bridge::from_enum(tag); }           \
  inline auto to_enum(const Variant& v) -> Enum { return Bridge::to_enum(v); }  \
  template <typename T>                                                         \
  inline auto make() -> Variant {                                               \
    return Bridge::template make<T>();                                          \
  }
}  // namespace sb

#endif  // SB_META_SPARSEBRIDGE_HPP
