#include <tuple>

#include "meta/TypeBridge.hpp"

#ifdef UNSYNCED
enum class Kind : std::size_t { A, B, C, Count };
struct A {};
struct B {};
auto make() { return sb::meta::TypeBridge<Kind, std::tuple<A, B>>::from_enum(Kind::A); }
#endif
