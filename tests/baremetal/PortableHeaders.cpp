// The whole logger, built for a target without an operating system: text and binary, direct, buffered and queued.
#include "logger/Logger.hpp"

#include <cstddef>
#include <span>
#include <string_view>

using namespace sb::logger;

namespace {

struct Uart {
  static void write(std::string_view) {}
  static void flush() {}
};

struct Port {
  static void write(std::span<const std::byte>) {}
};

struct Board {
  struct Lock {
    void lock() {}
    void unlock() {}
  };
  static constexpr bool has_threads = false;
  static auto context_id() -> std::uint32_t { return 0; }
  static auto now_ms() -> std::uint64_t { return 0; }
  static auto uptime_ms() -> std::uint64_t { return 0; }
};

using Lines = Sink<Board, Uart, Text<Uptime>>;
using Packets = Sink<Board, Uart, Binary<>, Async<1024>, MaxRecord<160>>;
using Batched = Sink<Board, Uart, Buffered<256>>;
using Link = Sink<Board, Serial<Port>, Binary<Stamp::Uptime>, Async<1024>>;

}  // namespace

static_assert(platform::Platform<Board>);
static_assert(sizeof(wire::PacketHeader) == 14);
static_assert(sizeof(wire::MetadataEntry) == 41);

auto exercise(int value, float ratio, const char* name) -> std::size_t {
  using namespace sb::logger::literals;
  Logger<"lines", Lines>::Info() << "value " << value << ' ' << ratio << name;
  Logger<"packets", Packets>::Error() << "value "_d << value << ratio << name;
  Logger<"stamped", Sink<Board, Uart, Binary<Stamp::Uptime>>>::Warning() << value;
  Logger<"batched", Batched>::Info() << value;
  Logger<"off", NullSink>::Info() << value;
  Logger<"serial", Link>::Info() << value;
  Link::poll();
  Batched::flush();
  return Packets::poll() + Packets::dropped();
}
