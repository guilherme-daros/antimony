#include <gtest/gtest.h>

// Include ALL 6 generated headers in forward order in one TU
#include "sb_types.hpp"
#include "sb_meta.hpp"
#include "sb_container.hpp"
#include "sb_logger.hpp"
#include "sb_event.hpp"
#include "antimony.hpp"

TEST(AmalgMixHeaders, ForwardOrderCompilesAndRuns) {
  using namespace sb::logger::literals;
  sb::container::RingBuffer<int, 4> rb;
  EXPECT_TRUE(rb.try_push(1));
  int v = 0;
  ASSERT_TRUE(rb.try_pop(v));
  EXPECT_EQ(v, 1);

  std::ostringstream oss;
  oss << "forward "_d << 1;
  EXPECT_EQ(oss.str(), "forward 1");
}
