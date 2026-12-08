#include <gtest/gtest.h>
#include <sstream>
#include "sb_logger.hpp"

TEST(AmalgSingleLogger, WorksStandalone) {
  using namespace sb::logger::literals;
  using Disabled = sb::logger::Logger<"Off", sb::logger::config::Disable>;
  Disabled::Info() << "ignored";

  std::ostringstream oss;
  sb::logger::config::detail::serialize_arg(oss, "hello "_d);
  sb::logger::config::detail::serialize_arg(oss, 42);

  ASSERT_NE(__start_sb_defmt_str, nullptr);
  const std::string_view table(__start_sb_defmt_str,
                               static_cast<size_t>(__stop_sb_defmt_str - __start_sb_defmt_str));
  EXPECT_EQ(sb::logger::config::detail::decode_payload(oss.str(), table), "hello 42");
}
