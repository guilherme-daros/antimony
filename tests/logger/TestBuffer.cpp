#include <cstdlib>
#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include <string>

#include "logger/Logger.hpp"

TEST(BufferTest, AutoFlushing) {
  constexpr const char* log_filename = "test_buffer_autoflush.log";
  if (std::filesystem::exists(log_filename)) {
    std::filesystem::remove(log_filename);
  }

  {
    using BufferedLogger = sb::logger::Logger<"AutoFlushDomain", sb::logger::Sink<sb::logger::File<"test_buffer_autoflush.log">, sb::logger::Buffered<40>>>;
    BufferedLogger::logging_level = sb::logger::Level::Info;

    // A single formatted log entry will exceed 40 characters
    BufferedLogger::Info() << "Auto flush message content";
  }

  // File should have received content automatically via auto-flush
  ASSERT_TRUE(std::filesystem::exists(log_filename));

  std::ifstream infile(log_filename);
  std::string line;
  std::getline(infile, line);
  infile.close();

  EXPECT_TRUE(line.find("AutoFlushDomain") != std::string::npos);
  EXPECT_TRUE(line.find("Auto flush message content") != std::string::npos);

  std::filesystem::remove(log_filename);
}

TEST(BufferTest, ManualFlushing) {
  constexpr const char* log_filename = "test_buffer_manualflush.log";
  if (std::filesystem::exists(log_filename)) {
    std::filesystem::remove(log_filename);
  }

  using BufferedLogger = sb::logger::Logger<"ManualFlushDomain", sb::logger::Sink<sb::logger::File<"test_buffer_manualflush.log">, sb::logger::Buffered<4000>>>;
  BufferedLogger::logging_level = sb::logger::Level::Info;

  BufferedLogger::Info() << "Buffered message prior to flush";

  // Check file size before manual flush (should be 0 or non-existent)
  if (std::filesystem::exists(log_filename)) {
    EXPECT_EQ(std::filesystem::file_size(log_filename), 0u);
  }

  BufferedLogger::flush();

  ASSERT_TRUE(std::filesystem::exists(log_filename));
  EXPECT_GT(std::filesystem::file_size(log_filename), 0u);

  std::ifstream infile(log_filename);
  std::string line;
  std::getline(infile, line);
  infile.close();

  EXPECT_TRUE(line.find("Buffered message prior to flush") != std::string::npos);

  std::filesystem::remove(log_filename);
}

TEST(BufferTest, FlushesAtExit) {
  GTEST_FLAG_SET(death_test_style, "threadsafe");
  constexpr const char* log_filename = "test_exit_flush.log";
  std::filesystem::remove(log_filename);
  using ExitLogger = sb::logger::Logger<"Exit", sb::logger::Sink<sb::logger::File<"test_exit_flush.log">, sb::logger::Buffered<4096>>>;

  EXPECT_EXIT(
      {
        ExitLogger::Info() << "last words";
        std::exit(0);
      },
      ::testing::ExitedWithCode(0), "");

  std::ifstream in(log_filename);
  std::string line;
  ASSERT_TRUE(static_cast<bool>(std::getline(in, line)));
  EXPECT_NE(line.find("last words"), std::string::npos);
  std::filesystem::remove(log_filename);
}
