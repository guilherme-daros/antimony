#include <gtest/gtest.h>
#include "logger/config/Timing.hpp"

TEST(TimingTest, ConceptCheck) {
  static_assert(sb::logger::config::IsTiming<sb::logger::config::Timestamp>);
  static_assert(sb::logger::config::IsTiming<sb::logger::config::Uptime>);
  SUCCEED();
}

TEST(TimingTest, TimestampFormat) {
  sb::logger::config::Timestamp ts;
  auto formatted = ts.get();
  EXPECT_FALSE(formatted.empty());
  EXPECT_EQ(ts.width(), 12u);
}

TEST(TimingTest, UptimeFormat) {
  sb::logger::config::Uptime uptime;
  auto formatted = uptime.get();
  EXPECT_FALSE(formatted.empty());
  EXPECT_GT(uptime.width(), 0u);
}

TEST(TimingTest, TimestampSecondsAndMillis) {
  using namespace std::chrono;
  const system_clock::time_point tp{hours{26} + minutes{3} + seconds{7} + milliseconds{45}};
  EXPECT_EQ(sb::logger::config::Timestamp::format(tp), "02:03:07:045");
}
