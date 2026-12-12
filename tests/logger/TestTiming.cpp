#include <chrono>

#include "logger/Logger.hpp"
#include <gtest/gtest.h>

TEST(TimingTest, ConceptCheck) {
  static_assert(sb::logger::IsClock<sb::logger::Timestamp>);
  static_assert(sb::logger::IsClock<sb::logger::Uptime>);
  SUCCEED();
}

TEST(TimingTest, TimestampFormat) {
  sb::logger::Timestamp ts;
  auto formatted = ts.get();
  EXPECT_FALSE(formatted.empty());
  EXPECT_EQ(ts.width(), 12u);
}

TEST(TimingTest, UptimeFormat) {
  sb::logger::Uptime uptime;
  auto formatted = uptime.get();
  EXPECT_FALSE(formatted.empty());
  EXPECT_GT(uptime.width(), 0u);
}

TEST(TimingTest, TimestampSecondsAndMillis) {
  using namespace std::chrono;
  const system_clock::time_point tp{hours{26} + minutes{3} + seconds{7} + milliseconds{45}};
  EXPECT_EQ(sb::logger::Timestamp::format(tp), "02:03:07:045");
}
