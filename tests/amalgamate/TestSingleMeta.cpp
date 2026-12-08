#include <gtest/gtest.h>
#include "sb_meta.hpp"

namespace {
enum class Code { One = 10, Two = 20 };
struct A { int v = 1; };
struct B { int v = 2; };
using Map = std::tuple<sb::meta::Mapping<Code::One, A>, sb::meta::Mapping<Code::Two, B>>;
}  // namespace

TEST(AmalgSingleMeta, WorksStandalone) {
  using Bridge = sb::meta::SparseBridge<Map>;
  auto v = Bridge::make<B>(5);
  EXPECT_EQ(Bridge::to_enum(v), Code::Two);

  int out = v >> sb::meta::match{[](const A& a) { return a.v; }, [](const B& b) { return b.v; }};
  EXPECT_EQ(out, 5);
}
