#include <gtest/gtest.h>
#include <sstream>
#include "sb_logger.hpp"

TEST(AmalgSingleLogger, WorksStandalone) {
  using namespace sb::logger::literals;
  using Disabled = sb::logger::Logger<"Off", sb::logger::NullSink>;
  Disabled::Info() << "ignored";

  sb::logger::Record<64> record;
  sb::logger::encode::serialize_arg<sb::logger::TextWriter, 32>(record, "hello "_d);
  sb::logger::encode::serialize_arg<sb::logger::TextWriter, 32>(record, 42);

  ASSERT_NE(__start_sb_defmt_str, nullptr);
  const std::string_view table(__start_sb_defmt_str,
                               static_cast<size_t>(__stop_sb_defmt_str - __start_sb_defmt_str));
  EXPECT_NE(table.find("hello "), std::string_view::npos);
  EXPECT_EQ(record.size(), 10U);  // tag + string id, tag + int32
}
