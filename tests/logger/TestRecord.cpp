// Fixed-size records, the byte queue, and a platform without threads run on the host.
#include <gtest/gtest.h>

#include <ios>
#include <string>

#include "Decode.hpp"
#include "Frames.hpp"
#include "logger/Logger.hpp"

using namespace sb::logger;

namespace {

struct Memory {
  static inline std::string written;
  static void write(std::string_view bytes) { written.append(bytes); }
  static void flush() {}
};

// What a bare-metal port provides, without an iostream of its own.
struct Board {
  struct Lock {
    void lock() {}
    void unlock() {}
  };
  static constexpr bool has_threads = false;
  static auto context_id() -> std::uint32_t { return 7; }
  static auto now_ms() -> std::uint64_t { return 93'787'045; }
  static auto uptime_ms() -> std::uint64_t { return 1; }
};

struct Point {
  int x;
  int y;
};
auto operator<<(TextWriter& out, const Point& p) -> TextWriter& { return out << '(' << p.x << ',' << p.y << ')'; }

auto message_of(const std::string& line) -> std::string { return line.substr(line.find("TestRecord.cpp") + 21); }

}  // namespace

TEST(RecordTest, ByteQueueWrapsAndRefusesWhenFull) {
  delivery::ByteQueue<16, Board::Lock> queue;
  char out[16];
  for (int i = 0; i < 20; ++i) {
    ASSERT_TRUE(queue.try_push("abcde"));
    ASSERT_TRUE(queue.try_push("fg"));
    EXPECT_FALSE(queue.try_push("hijklm"));
    EXPECT_EQ(std::string(out, queue.pop(out)), "abcde");
    EXPECT_EQ(std::string(out, queue.pop(out)), "fg");
    EXPECT_EQ(queue.pop(out), 0U);
  }
}

TEST(RecordTest, BuiltInFormatterNeedsNoThreadsOrStreams) {
  Memory::written.clear();
  using Out = Sink<Board, Memory, Async<1024>>;
  using L = Logger<"board", Out>;

  L::Info() << "v=" << -12 << ' ' << 3.14159 << ' ' << true << ' ' << Point{1, 2} << ' ' << static_cast<void*>(nullptr);
  EXPECT_EQ(Memory::written, "");  // queued until the application asks
  EXPECT_EQ(Out::poll(), 1U);

  EXPECT_EQ(Memory::written.substr(0, 24), "[02:03:07:045] [     7] ");
  EXPECT_EQ(message_of(Memory::written), "v=-12 3.14159 1 (1,2) 0x0\n");
}

TEST(RecordTest, FullQueueDropsAndCounts) {
  Memory::written.clear();
  using Out = Sink<Board, Memory, MaxRecord<160>, Async<256>>;
  using L = Logger<"drop", Out>;

  for (int i = 0; i < 10; ++i) L::Info() << "record " << i;
  EXPECT_GT(Out::dropped(), 0U);
  EXPECT_EQ(Out::poll() + Out::dropped(), 10U);
}

TEST(RecordTest, LongLineIsCutAndMarked) {
  Memory::written.clear();
  using L = Logger<"cut", Sink<Board, Memory, MaxRecord<160>>>;

  L::Info() << std::string(500, 'x');

  EXPECT_EQ(Memory::written.size(), 160U);
  EXPECT_TRUE(Memory::written.ends_with("xxx...\n"));
}

TEST(RecordTest, BinaryRecordIsCutAndStillDecodes) {
  Memory::written.clear();
  using L = Logger<"cut-binary", Sink<Board, Memory, MaxRecord<160>, Binary<>>>;

  L::Info() << 1 << std::string(500, 'y') << 2;

  const auto records = test::records_in(Memory::written);
  ASSERT_EQ(records.size(), 1U);
  ASSERT_LE(records[0].size(), 160U);
  const auto decoded = tools::decode_payload(std::string_view{records[0]}.substr(sizeof(wire::PacketHeader)));
  EXPECT_TRUE(decoded.starts_with("1yyyy"));
  EXPECT_TRUE(decoded.ends_with("y<truncated>"));
}

TEST(RecordTest, ManipulatorsWorkOnPosix) {
  Memory::written.clear();
  using L = Logger<"manip", Sink<Memory>>;

  L::Info() << std::hex << 255 << ' ' << std::boolalpha << true;

  EXPECT_EQ(message_of(Memory::written), "ff true\n");
}
