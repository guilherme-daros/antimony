// Pins the exact bytes each configuration writes, so that restructuring the logger cannot change them unnoticed.
#include <gtest/gtest.h>

#include <cstring>
#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>

#include "Frames.hpp"
#include "logger/Logger.hpp"

namespace {

using namespace sb::logger;

auto read_all(const char* path) -> std::string {
  std::ifstream in(path, std::ios::binary);
  std::ostringstream out;
  out << in.rdbuf();
  return out.str();
}

// Replaces the two fields that differ from run to run.
auto mask(const std::string& text) -> std::string {
  static const std::regex time{R"(\[\d\d:\d\d:\d\d:\d{3}\])"};
  static const std::regex thread{R"(\[[ \d]{6}\])"};
  return std::regex_replace(std::regex_replace(text, time, "[TIME]"), thread, "[TID]");
}

// The layout of one text line: time, thread, domain (30), level, file (20), message.
auto line(const std::string& domain, const char* color, const char* level, const std::string& message) -> std::string {
  const std::string file = "TestGolden.cpp";
  return "[TIME] [TID] " + std::string(30 - domain.size(), ' ') + domain + " " + color + " " + level + " \033[0;m " +
         file + std::string(20 - file.size(), ' ') + " " + message + "\n";
}

template <typename L>
void log_every_level() {
  L::logging_level = Level::Debug;
  L::Debug() << "d " << 1;
  L::Info() << "i " << 2.5;
  L::Warning() << "w " << true;
  L::Error() << "e " << 'c';
}

auto every_level(const std::string& domain) -> std::string {
  return line(domain, "\033[1;44m", "D", "d 1") + line(domain, "\033[1;42m", "I", "i 2.5") +
         line(domain, "\033[1;43m", "W", "w 1") + line(domain, "\033[1;41m", "E", "e c");
}

template <typename L>
void expect_text(const char* path, const std::string& domain) {
  log_every_level<L>();
  L::flush();
  EXPECT_EQ(mask(read_all(path)), every_level(domain));
  std::filesystem::remove(path);
}

}  // namespace

TEST(GoldenTextTest, Direct) {
  std::filesystem::remove("golden_direct.log");
  expect_text<Logger<"Direct", Sink<File<"golden_direct.log">>>>("golden_direct.log", "Direct");
}

TEST(GoldenTextTest, Buffered) {
  std::filesystem::remove("golden_buffered.log");
  expect_text<Logger<"Buffered", Sink<File<"golden_buffered.log">, Buffered<4096>>>>(
      "golden_buffered.log", "Buffered");
}

TEST(GoldenTextTest, Async) {
  std::filesystem::remove("golden_async.log");
  expect_text<Logger<"Async", Sink<File<"golden_async.log">, Async<>>>>("golden_async.log", "Async");
}

TEST(GoldenTextTest, Console) {
  ::testing::internal::CaptureStdout();
  log_every_level<Logger<"Console">>();
  EXPECT_EQ(mask(::testing::internal::GetCapturedStdout()), every_level("Console"));
}

TEST(GoldenTextTest, FilteredRecordsWriteNothing) {
  std::filesystem::remove("golden_filtered.log");
  using L = Logger<"Filtered", Sink<File<"golden_filtered.log">>>;
  L::logging_level = Level::Error;
  L::Debug() << "no";
  L::Info() << "no";
  L::Warning() << "no";
  EXPECT_EQ(read_all("golden_filtered.log"), "");
  std::filesystem::remove("golden_filtered.log");
}

namespace {

// header: log_id, file hash, line, payload length, all little-endian. The log_id depends on the link.
auto payload_of(const std::string& written) -> std::string {
  const auto records = test::records_in(written);
  EXPECT_EQ(records.size(), 1U);
  const std::string stream = records.empty() ? std::string{} : records.front();
  EXPECT_GE(stream.size(), 14U);
  const auto byte = [&stream](std::size_t i) { return static_cast<std::uint32_t>(static_cast<unsigned char>(stream[i])); };
  const auto u32 = [&byte](std::size_t i) { return byte(i) | byte(i + 1) << 8 | byte(i + 2) << 16 | byte(i + 3) << 24; };
  EXPECT_EQ(u32(4), wire::file_hash("TestGolden.cpp"));
  EXPECT_GT(u32(8), 0U);
  EXPECT_EQ(stream.size(), 14U + (byte(12) | byte(13) << 8));
  return stream.substr(14);
}

template <typename L>
void expect_binary(const char* path) {
  L::Info() << static_cast<std::int16_t>(-2) << static_cast<std::uint32_t>(7) << true << 'z' << "hi";
  L::flush();
  // Each argument is a type tag followed by its little-endian value.
  const std::string expected{"\x05\xfe\xff" "\x0a\x07\x00\x00\x00" "\x02\x01" "\x03z" "\x01\x02\x00hi", 17};
  EXPECT_EQ(payload_of(read_all(path)), expected);
  std::filesystem::remove(path);
}

}  // namespace

TEST(GoldenBinaryTest, Direct) {
  std::filesystem::remove("golden_direct.bin");
  expect_binary<Logger<"GoldenDirect", Sink<File<"golden_direct.bin">, Binary<>>>>("golden_direct.bin");
}

TEST(GoldenBinaryTest, Async) {
  std::filesystem::remove("golden_async.bin");
  expect_binary<Logger<"GoldenAsync", Sink<File<"golden_async.bin">, Async<>, Binary<>>>>(
      "golden_async.bin");
}

TEST(GoldenBinaryTest, BufferedRecordsWaitForFlush) {
  std::filesystem::remove("golden_buffered.bin");
  using L = Logger<"GoldenBuffered", Sink<File<"golden_buffered.bin">, Buffered<4096>, Binary<>>>;
  L::Info() << 1;
  EXPECT_EQ(std::filesystem::file_size("golden_buffered.bin"), 0U);
  L::flush();
  EXPECT_EQ(test::records_in(read_all("golden_buffered.bin")).size(), 1U);
  std::filesystem::remove("golden_buffered.bin");
}
