#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <type_traits>

#include "logger/Logger.hpp"

using namespace sb::logger;

namespace {
auto count_lines(const char* path, const std::string& ending) -> int {
  std::ifstream in(path);
  std::string line;
  int count = 0;
  while (std::getline(in, line)) {
    if (line.ends_with(ending)) ++count;
  }
  return count;
}
}  // namespace

TEST(SinkTest, OptionOrderDoesNotMatter) {
  using A = Sink<File<"order.log">, Buffered<64>>;
  using B = Sink<Buffered<64>, File<"order.log">>;
  static_assert(std::is_same_v<A::Delivery, B::Delivery>);
  static_assert(std::is_same_v<Sink<>::Delivery, Sink<Console, Direct, Text<>>::Delivery>);
}

TEST(SinkTest, LoggersSharingAnAsyncFileDoNotRace) {
  std::filesystem::remove("shared_async.log");
  using Shared = Sink<File<"shared_async.log">, Async<>>;
  using A = Logger<"A", Shared>;
  using B = Logger<"B", Shared>;
  using C = Logger<"C", Sink<File<"shared_async.log">>>;  // another delivery on the same file

  std::thread a([] { for (int i = 0; i < 2000; ++i) A::Info() << "aaaaaaaa"; });
  std::thread b([] { for (int i = 0; i < 2000; ++i) B::Info() << "aaaaaaaa"; });
  std::thread c([] { for (int i = 0; i < 2000; ++i) C::Info() << "aaaaaaaa"; });
  a.join();
  b.join();
  c.join();
  Shared::flush();

  EXPECT_EQ(count_lines("shared_async.log", " aaaaaaaa"), 6000);
  std::filesystem::remove("shared_async.log");
}

TEST(SinkTest, FloorCompilesStatementsOut) {
  std::filesystem::remove("floor.log");
  using Out = Sink<File<"floor.log">>;
  using L = Logger<"Floor", Out, Level::Warning>;
  L::logging_level = Level::Debug;

  L::Debug() << "gone";
  L::Info() << "gone";
  L::Warning() << "kept";
  L::Error() << "kept";

  static_assert(std::is_same_v<decltype(L::Info()), detail::NullLine>);
  EXPECT_EQ(count_lines("floor.log", " kept"), 2);
  EXPECT_EQ(count_lines("floor.log", " gone"), 0);
  std::filesystem::remove("floor.log");
}
