#include <gtest/gtest.h>

#include <span>
#include <string>

#include "Frames.hpp"
#include "logger/Logger.hpp"

using namespace sb::logger;

namespace {

struct Wire {
  static inline std::string bytes;
  static void write(std::span<const std::byte> out) {
    bytes.append(reinterpret_cast<const char*>(out.data()), out.size());
  }
};

struct Clocked {
  struct Lock {
    void lock() {}
    void unlock() {}
  };
  static constexpr bool has_threads = false;
  static inline std::uint64_t time = 0;
  static auto context_id() -> std::uint32_t { return 0; }
  static auto now_ms() -> std::uint64_t { return time; }
  static auto uptime_ms() -> std::uint64_t { return time; }
  static auto build_id() -> std::string_view { return {"\x01\x00\x02", 3}; }
};

auto types_in(std::string_view stream) -> std::string {
  std::string types;
  for (const auto& frame : test::frames_in(stream)) types += frame.type == wire::FrameType::Start ? 'S' : 'R';
  return types;
}

}  // namespace

TEST(SerialTest, CrcMatchesTheStandardCheckValue) { EXPECT_EQ(wire::crc16("123456789"), 0x29B1); }

TEST(SerialTest, FramesContainNoZeroAndRoundTrip) {
  for (const std::size_t size : {0U, 1U, 253U, 254U, 255U, 600U}) {
    for (const bool zeros : {false, true}) {
      std::string data(size, 'a');
      if (zeros) {
        for (std::size_t i = 0; i < size; i += 3) data[i] = '\0';
      }
      std::string frame(wire::max_frame_size(size), '?');
      frame.resize(wire::encode_frame(wire::FrameType::Record, data, frame.data()));

      ASSERT_EQ(frame.find('\0'), frame.size() - 1) << size;
      const auto decoded = tools::decode_frame(std::string_view{frame}.substr(0, frame.size() - 1));
      ASSERT_TRUE(decoded.has_value()) << size;
      EXPECT_EQ(decoded->data, data) << size;
    }
  }
}

TEST(SerialTest, DamagedFramesAreRejected) {
  std::string frame(wire::max_frame_size(5), '?');
  frame.resize(wire::encode_frame(wire::FrameType::Record, "hello", frame.data()) - 1);
  for (std::size_t i = 0; i < frame.size(); ++i) {
    std::string damaged = frame;
    damaged[i] ^= 0x10;
    const auto decoded = tools::decode_frame(damaged);
    EXPECT_TRUE(!decoded || decoded->data != "hello") << i;
  }
  EXPECT_FALSE(tools::decode_frame(std::string_view{frame}.substr(1)).has_value());
}

TEST(SerialTest, BuildIdIsSentFirstAndAgainAfterTheInterval) {
  Wire::bytes.clear();
  Clocked::time = 0;
  using Link = Sink<Clocked, Serial<Wire>, Binary<Stamp::None, 1000>>;
  using Other = Sink<Clocked, Serial<Wire>, Binary<Stamp::None, 1000>, Buffered<1>, MaxRecord<256>>;
  using A = Logger<"a", Link>;
  using B = Logger<"b", Other>;  // another sink on the same port shares the schedule

  A::Info() << 1;
  B::Info() << 2;
  Clocked::time = 999;
  A::Info() << 3;
  Clocked::time = 1000;
  B::Info() << 4;

  EXPECT_EQ(types_in(Wire::bytes), "SRRRSR");
  const auto frames = test::frames_in(Wire::bytes);
  EXPECT_EQ(frames[0].data, (std::string{"\x02\x01\x00\x02", 4}));
}

TEST(SerialTest, ReceiverResynchronizesAfterLosingBytes) {
  Wire::bytes.clear();
  Clocked::time = 0;
  struct Port2 : Wire {};
  using L = Logger<"resync", Sink<Clocked, Serial<Port2>, Binary<>>>;
  L::Info() << 1;
  L::Info() << 2;
  L::Info() << 3;

  // Join in the middle of the second frame.
  const auto second = Wire::bytes.find('\0', 1);
  EXPECT_EQ(test::records_in(std::string_view{Wire::bytes}.substr(second + 5)).size(), 2U);
}

TEST(SerialTest, PosixHasABuildId) { EXPECT_FALSE(platform::Posix::build_id().empty()); }
