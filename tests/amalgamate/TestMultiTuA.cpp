#include <gtest/gtest.h>
#include <cstring>
#include <sstream>
#include <string>

#include "antimony.hpp"

// Defined in TestMultiTuB.cpp (separate TU also including antimony.hpp)
auto multi_tu_b_pool_addr() -> void*;
auto multi_tu_b_serialize_deferred() -> std::string;
auto multi_tu_b_signal_enable_usr2() -> sb::Result<void>;

TEST(AmalgMultiTuOdr, SharedSingletonsAndCrossTuDefmtSections) {
  using namespace sb::logger::literals;

  // ThreadPool::Instance() must be the exact same singleton across TUs
  void* addr_a = &sb::types::ThreadPool::Instance();
  void* addr_b = multi_tu_b_pool_addr();
  EXPECT_EQ(addr_a, addr_b);

  // SignalManager inline static state shared across TUs
  EXPECT_TRUE(multi_tu_b_signal_enable_usr2().has_value());
  EXPECT_TRUE(sb::system::SignalManager::enable(sb::system::Signal::Enum::SIGUSR2).has_value());

  // Cross-TU sb_defmt_str section merging: decode strings serialized in TU A and TU B
  sb::logger::Record<64> record_a;
  sb::logger::encode::serialize_arg<sb::logger::TextWriter, 32>(record_a, "from_tu_a="_d);
  sb::logger::encode::serialize_arg<sb::logger::TextWriter, 32>(record_a, 111);

  std::string payload_b = multi_tu_b_serialize_deferred();

  ASSERT_NE(__start_sb_defmt_str, nullptr);
  const std::string_view str_table(__start_sb_defmt_str,
                                   static_cast<size_t>(__stop_sb_defmt_str - __start_sb_defmt_str));

  // Each record refers into the one table that the linker built from both translation units.
  const auto referenced = [&str_table](const std::string& payload) {
    std::uint32_t id = 0;
    std::memcpy(&id, payload.data() + 1, sizeof(id));
    return std::string_view{str_table.substr(id).data()};
  };
  EXPECT_EQ(referenced(std::string{record_a.view()}), "from_tu_a=");
  EXPECT_EQ(referenced(payload_b), "from_tu_b=");
}
