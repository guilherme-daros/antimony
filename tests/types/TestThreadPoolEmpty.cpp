#include <gtest/gtest.h>

#include <chrono>

#include "types/ThreadPool.hpp"

// On its own, because the worker count is fixed by the first use of the pool.
TEST(TypesThreadPoolTest, ZeroThreadsStillRunsTasks) {
  sb::types::ThreadPool::SetConfig(0);
  auto done = sb::types::ThreadPool::Instance().enqueue([] {});
  EXPECT_EQ(done.wait_for(std::chrono::seconds(5)), std::future_status::ready);
}
