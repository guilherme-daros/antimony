#ifndef SB_META_META_HPP
#define SB_META_META_HPP

#include <concepts>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

namespace sb::meta {

// --- Type Routing Utilities ---

template <typename Base, auto Predicate, typename... Types>
struct TypeFinder;

template <auto F, typename T>
concept PredicateLambda = requires {
	{ F.template operator()<T>() } -> std::convertible_to<bool>;
};

template <auto F, typename T>
concept PredicateIsTrue = PredicateLambda<F, T> && F.template operator()<T>();

template <auto F, typename T>
concept PredicateIsFalse = PredicateLambda<F, T> && !F.template operator()<T>();

template <typename Base, auto Predicate, typename First, typename... Rest>
	requires PredicateIsTrue<Predicate, First>
struct TypeFinder<Base, Predicate, First, Rest...> {
	using type = First;
};

template <typename Base, auto Predicate, typename First, typename... Rest>
	requires PredicateIsFalse<Predicate, First>
struct TypeFinder<Base, Predicate, First, Rest...> {
	using type = typename TypeFinder<Base, Predicate, Rest...>::type;
};

template <typename Base, auto Predicate>
struct TypeFinder<Base, Predicate> {
	using type = typename Base::Default;
};

template <typename Base, auto Predicate, typename... Types>
using TypeFinder_t = typename TypeFinder<Base, Predicate, Types...>::type;

template <auto Predicate, typename... Types>
struct AnyOf;

template <auto Predicate, typename First, typename... Rest>
	requires PredicateIsTrue<Predicate, First>
struct AnyOf<Predicate, First, Rest...> {
	static constexpr bool value = true;
};

template <auto Predicate, typename First, typename... Rest>
	requires PredicateIsFalse<Predicate, First>
struct AnyOf<Predicate, First, Rest...> {
	static constexpr bool value = AnyOf<Predicate, Rest...>::value;
};

template <auto Predicate>
struct AnyOf<Predicate> {
	static constexpr bool value = false;
};

template <auto Predicate, typename... Types>
inline constexpr bool any_of = AnyOf<Predicate, Types...>::value;

// --- Variant & Mapping Utilities ---

template <auto V, typename T>
struct Mapping {
	using type = T;
	static constexpr auto value = V;
};

template <typename T>
struct to_variant;

template <typename... Args>
struct to_variant<std::tuple<Args...>> {
	using type = std::variant<Args...>;
};

template <typename MappingsTuple>
struct mappings_to_variant;

template <typename... Ms>
struct mappings_to_variant<std::tuple<Ms...>> {
	using type = std::variant<typename Ms::type...>;
};

template <typename... Handlers>
struct match;

template <typename First>
struct match<First> : First {
	using First::operator();
};

template <typename First, typename... Rest>
struct match<First, Rest...> : First, match<Rest...> {
	using First::operator();
	using match<Rest...>::operator();
};

template <typename... Handlers>
match(Handlers...) -> match<Handlers...>;

template <typename T>
struct is_std_variant : std::false_type {};

template <typename... Ts>
struct is_std_variant<std::variant<Ts...>> : std::true_type {};

template <typename T>
inline constexpr bool is_std_variant_v =
    is_std_variant<std::remove_cvref_t<T>>::value;

template <typename V>
concept std_variant = is_std_variant_v<V>;

template <typename Variant, typename Matcher>
  requires std_variant<Variant>
auto operator>>(Variant&& v, Matcher&& m) {
	return std::visit(std::forward<Matcher>(m), std::forward<Variant>(v));
}

template <typename T, std_variant V, typename Fn>
constexpr bool if_get(V& v, Fn&& fn) {
	if (auto* p = std::get_if<T>(&v)) {
		std::forward<Fn>(fn)(*p);
		return true;
	}
	return false;
}
}

#endif  // SB_META_META_HPP
