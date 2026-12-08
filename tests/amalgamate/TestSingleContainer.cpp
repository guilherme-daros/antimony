#include <gtest/gtest.h>
#include "sb_container.hpp"

TEST(AmalgSingleContainer, WorksStandalone) {
  sb::container::RingBuffer<int, 4> rb;
  EXPECT_TRUE(rb.try_push(42));
  int v = 0;
  ASSERT_TRUE(rb.try_pop(v));
  EXPECT_EQ(v, 42);

  sb::container::SlotMap<int, 4> sm;
  auto r = sm.emplace(7);
  ASSERT_TRUE(sm.is_valid(r));
  EXPECT_EQ(sm[r], 7);

  sb::container::FibonacciHeap<int, 16> fh;
  fh.insert(9);
  fh.insert(3);
  EXPECT_EQ(fh.top(), 3);

  sb::container::ConcurrentHeap<int, 16, 8> ch;
  ch.push(11);
  EXPECT_EQ(ch.pop(), 11);
}
