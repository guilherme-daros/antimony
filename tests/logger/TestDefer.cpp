#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>

#include "Decode.hpp"
#include "logger/Logger.hpp"
#include "logger/config/Async.hpp"
#include "logger/config/Defer.hpp"
#include "logger/config/Output.hpp"

TEST(DeferTest, BinaryPacketGeneration) {
  using namespace sb::logger::literals;
  constexpr const char* log_filename = "test_defer_output.bin";

  using DeferLogger = sb::logger::Logger<"TestDeferDomain",
                                         sb::logger::config::File<"test_defer_output.bin">,
                                         sb::logger::config::Defer>;
  DeferLogger::logging_level = sb::logger::Level::Debug;

  DeferLogger::Info() << "Binary deferred string "_d << 999;
  DeferLogger::Warning() << "Warn pi="_d << 3.14159 << " ok="_d << true << " ch="_d << 'X';

  ASSERT_TRUE(std::filesystem::exists(log_filename));
  ASSERT_NE(__start_sb_defmt, nullptr);
  ASSERT_NE(__start_sb_defmt_str, nullptr);
  const std::string_view str_table(__start_sb_defmt_str,
                                   static_cast<size_t>(__stop_sb_defmt_str - __start_sb_defmt_str));

  std::ifstream in(log_filename, std::ios::binary);
  ASSERT_TRUE(in.is_open());

  sb::logger::config::PacketHeader hdr1{};
  ASSERT_TRUE(static_cast<bool>(in.read(reinterpret_cast<char*>(&hdr1), sizeof(hdr1))));
  std::string payload1(hdr1.payload_len, '\0');
  ASSERT_TRUE(static_cast<bool>(in.read(payload1.data(), hdr1.payload_len)));

  sb::logger::config::PacketHeader hdr2{};
  ASSERT_TRUE(static_cast<bool>(in.read(reinterpret_cast<char*>(&hdr2), sizeof(hdr2))));
  std::string payload2(hdr2.payload_len, '\0');
  ASSERT_TRUE(static_cast<bool>(in.read(payload2.data(), hdr2.payload_len)));

  // 1B tag + 4B str_id + 1B tag + 4B int32 = 10 bytes (no string bytes on the wire)
  EXPECT_EQ(hdr1.payload_len, 10U);
  EXPECT_NE(hdr1.log_id, hdr2.log_id);
  EXPECT_STREQ(__start_sb_defmt[hdr1.log_id].domain, "TestDeferDomain");
  EXPECT_STREQ(__start_sb_defmt[hdr1.log_id].level, "I");
  EXPECT_STREQ(__start_sb_defmt[hdr2.log_id].domain, "TestDeferDomain");
  EXPECT_STREQ(__start_sb_defmt[hdr2.log_id].level, "W");

  EXPECT_EQ(sb::logger::tools::decode_payload(payload1, str_table), "Binary deferred string 999");
  EXPECT_EQ(sb::logger::tools::decode_payload(payload2, str_table), "Warn pi=3.14159 ok=true ch=X");

  std::filesystem::remove(log_filename);
}

TEST(DeferTest, AsyncDeferComposition) {
  using namespace sb::logger::literals;
  constexpr const char* log_filename = "test_async_defer_output.bin";

  using AsyncDeferLogger = sb::logger::Logger<"AsyncDeferDomain",
                                              sb::logger::config::File<"test_async_defer_output.bin">,
                                              sb::logger::config::Async,
                                              sb::logger::config::Defer>;
  AsyncDeferLogger::logging_level = sb::logger::Level::Info;

  AsyncDeferLogger::Info() << "Async + Defer composition string "_d << 777;
  AsyncDeferLogger::flush();

  ASSERT_TRUE(std::filesystem::exists(log_filename));
  ASSERT_NE(__start_sb_defmt_str, nullptr);
  const std::string_view str_table(__start_sb_defmt_str,
                                   static_cast<size_t>(__stop_sb_defmt_str - __start_sb_defmt_str));

  std::ifstream in(log_filename, std::ios::binary);
  sb::logger::config::PacketHeader hdr{};
  ASSERT_TRUE(static_cast<bool>(in.read(reinterpret_cast<char*>(&hdr), sizeof(hdr))));
  std::string payload(hdr.payload_len, '\0');
  ASSERT_TRUE(static_cast<bool>(in.read(payload.data(), hdr.payload_len)));

  EXPECT_EQ(hdr.payload_len, 10U);
  EXPECT_EQ(sb::logger::tools::decode_payload(payload, str_table),
            "Async + Defer composition string 777");

  std::filesystem::remove(log_filename);
}

namespace {
struct CustomPoint {
  int x;
  int y;
};
auto operator<<(std::ostream& os, const CustomPoint& p) -> std::ostream& {
  return os << "(" << p.x << "," << p.y << ")";
}
}  // namespace

TEST(DeferTest, AllArgTypesRoundTrip) {
  using namespace sb::logger::literals;
  namespace detail = sb::logger::config::detail;

  std::ostringstream oss;
  detail::serialize_arg(oss, "prefix="_d);
  detail::serialize_arg(oss, true);
  detail::serialize_arg(oss, ' ');
  detail::serialize_arg(oss, false);
  detail::serialize_arg(oss, ' ');
  detail::serialize_arg(oss, static_cast<int8_t>(-7));
  detail::serialize_arg(oss, ' ');
  detail::serialize_arg(oss, static_cast<int16_t>(-300));
  detail::serialize_arg(oss, ' ');
  detail::serialize_arg(oss, static_cast<int32_t>(-100000));
  detail::serialize_arg(oss, ' ');
  detail::serialize_arg(oss, static_cast<int64_t>(-9000000000LL));
  detail::serialize_arg(oss, ' ');
  detail::serialize_arg(oss, static_cast<uint8_t>(250));
  detail::serialize_arg(oss, ' ');
  detail::serialize_arg(oss, static_cast<uint16_t>(60000));
  detail::serialize_arg(oss, ' ');
  detail::serialize_arg(oss, static_cast<uint32_t>(4000000000U));
  detail::serialize_arg(oss, ' ');
  detail::serialize_arg(oss, static_cast<uint64_t>(12345678901234ULL));
  detail::serialize_arg(oss, ' ');
  detail::serialize_arg(oss, 1.5f);
  detail::serialize_arg(oss, ' ');
  detail::serialize_arg(oss, 2.25);
  detail::serialize_arg(oss, ' ');
  detail::serialize_arg(oss, std::string("dyn"));
  detail::serialize_arg(oss, ' ');
  const char* null_cstr = nullptr;
  detail::serialize_arg(oss, null_cstr);
  detail::serialize_arg(oss, ' ');
  detail::serialize_arg(oss, CustomPoint{3, 4});
  detail::serialize_arg(oss, ' ');
  const void* ptr = reinterpret_cast<const void*>(static_cast<uintptr_t>(0xdeadbeef));
  detail::serialize_arg(oss, ptr);

  ASSERT_NE(__start_sb_defmt_str, nullptr);
  const std::string_view str_table(__start_sb_defmt_str,
                                   static_cast<size_t>(__stop_sb_defmt_str - __start_sb_defmt_str));

  const std::string decoded = sb::logger::tools::decode_payload(oss.str(), str_table);
  EXPECT_EQ(decoded,
            "prefix=true false -7 -300 -100000 -9000000000 250 60000 4000000000 12345678901234 1.5 2.25 dyn (null) "
            "(3,4) 0xdeadbeef");
}

TEST(DeferTest, HandlesTruncatedAndUnknownPayloadsSafely) {
  namespace detail = sb::logger::config::detail;

  // Unknown tag
  std::string bad_tag(1, static_cast<char>(0xFE));
  EXPECT_NE(sb::logger::tools::decode_payload(bad_tag).find("unknown tag"), std::string::npos);

  // Truncated int32 (only 2 bytes instead of 4)
  std::string trunc_i32;
  trunc_i32.push_back(static_cast<char>(sb::logger::config::ArgType::Int32));
  trunc_i32.push_back(0x01);
  trunc_i32.push_back(0x02);
  EXPECT_NE(sb::logger::tools::decode_payload(trunc_i32).find("truncated"), std::string::npos);

  // Out-of-bounds deferred string id
  std::string bad_str_id;
  bad_str_id.push_back(static_cast<char>(sb::logger::config::ArgType::DeferredStr));
  uint32_t huge_id = 0x12345678;
  bad_str_id.append(reinterpret_cast<const char*>(&huge_id), sizeof(huge_id));
  EXPECT_NE(sb::logger::tools::decode_payload(bad_str_id, "abc").find("unknown str"), std::string::npos);
}

TEST(DeferTest, DeferredLiteralWorksWithStandardOstream) {
  using namespace sb::logger::literals;
  std::ostringstream oss;
  oss << "plain stream "_d << 42;
  EXPECT_EQ(oss.str(), "plain stream 42");
}

TEST(DeferTest, RecordsCallSite) {
  constexpr const char* log_filename = "test_defer_location.bin";
  std::filesystem::remove(log_filename);
  using SiteLogger = sb::logger::Logger<"SiteDomain",
                                        sb::logger::config::File<"test_defer_location.bin">,
                                        sb::logger::config::Defer>;

  const uint32_t first_line = __LINE__ + 1;
  SB_LOG(SiteLogger, Info) << 1;
  SB_LOG(SiteLogger, Info) << 2;
  SiteLogger::Info() << 3;

  std::ifstream in(log_filename, std::ios::binary);
  const auto next_entry = [&in]() -> const sb::logger::config::MetadataEntry& {
    sb::logger::config::PacketHeader header{};
    in.read(reinterpret_cast<char*>(&header), sizeof(header));
    in.ignore(header.payload_len);
    return __start_sb_defmt[header.log_id];
  };

  const auto& first = next_entry();
  EXPECT_STREQ(first.file, "TestDefer.cpp");
  EXPECT_EQ(first.line, first_line);
  EXPECT_EQ(next_entry().line, first_line + 1);
  const auto& plain = next_entry();
  EXPECT_STREQ(plain.file, "?");
  EXPECT_EQ(plain.line, 0U);

  std::filesystem::remove(log_filename);
}
