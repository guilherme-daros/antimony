#include <gtest/gtest.h>

#include "logger/Logger.hpp"

using sb::logger::Timestamp;
using sb::logger::Uptime;

TEST(TimingTest, ConceptCheck) {
  static_assert(sb::logger::IsClock<Timestamp>);
  static_assert(sb::logger::IsClock<Uptime>);
  SUCCEED();
}

TEST(TimingTest, TimestampFormat) {
  char out[24];
  // 26 h 3 min 7.045 s after the epoch is 02:03:07.045 on the second day.
  EXPECT_EQ(Timestamp::format(93'787'045, out), "02:03:07:045");
}

TEST(TimingTest, UptimeFormat) {
  char out[24];
  EXPECT_EQ(Uptime::format(7'045, out), "    7.045");
  EXPECT_EQ(Uptime::format(1'234'567'008, out), "1234567.008");
}
