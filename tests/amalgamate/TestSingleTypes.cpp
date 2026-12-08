#include <gtest/gtest.h>
#include "sb_types.hpp"

namespace {
enum class Mode { Fast, Safe };
struct Dummy {};
}  // namespace

TEST(AmalgSingleTypes, WorksStandalone) {
  constexpr auto lit = sb::types::StringLiteral("abc") + "def";
  static_assert(lit.view() == "abcdef");
  static_assert(sb::types::EnumStr<Mode::Fast>::get().view() == "Fast");
  static_assert(sb::types::Typename<int>::get().view() == "int");

  sb::Result<int> ok = 7;
  ASSERT_TRUE(ok.has_value());
  EXPECT_EQ(*ok, 7);

  sb::types::Exception<Dummy> ex;
  EXPECT_NE(ex.base_.find("Dummy"), std::string::npos);

  auto fut = sb::types::ThreadPool::Instance().enqueue([] { return 99; });
  EXPECT_EQ(fut.get(), 99);
}
