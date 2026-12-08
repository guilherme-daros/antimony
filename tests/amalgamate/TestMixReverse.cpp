#include <gtest/gtest.h>

// Include ALL 6 generated headers in reverse order in one TU
#include "antimony.hpp"
#include "sb_event.hpp"
#include "sb_logger.hpp"
#include "sb_container.hpp"
#include "sb_meta.hpp"
#include "sb_types.hpp"

TEST(AmalgMixHeaders, ReverseOrderCompilesAndRuns) {
  using namespace sb::logger::literals;
  sb::container::SlotMap<int, 4> sm;
  auto r = sm.emplace(2);
  ASSERT_TRUE(sm.is_valid(r));
  EXPECT_EQ(sm[r], 2);

  std::ostringstream oss;
  oss << "reverse "_d << 2;
  EXPECT_EQ(oss.str(), "reverse 2");
}
