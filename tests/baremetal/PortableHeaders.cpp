// The whole logger, built for a target without an operating system: text and binary, direct, buffered and queued.
#include "logger/Logger.hpp"

#include <cstddef>
#include <string_view>

using namespace sb::logger;

namespace {

struct Uart {
  static void write(std::string_view) {}
  static void flush() {}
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
using Packets = Sink<Board, Uart, Binary, Async<1024>, MaxRecord<160>>;
using Batched = Sink<Board, Uart, Buffered<256>>;

}  // namespace

static_assert(platform::Platform<Board>);
static_assert(sizeof(wire::PacketHeader) == 6);
static_assert(sizeof(wire::MetadataEntry) == 108);

auto exercise(int value, float ratio, const char* name) -> std::size_t {
  using namespace sb::logger::literals;
  Logger<"lines", Lines>::Info() << "value " << value << ' ' << ratio << name;
  Logger<"packets", Packets>::Error() << "value "_d << value << ratio << name;
  using Macro = Logger<"packets", Packets>;  // a macro argument cannot hold the commas of a template
  SB_LOG(Macro, Warning) << value;
  Logger<"batched", Batched>::Info() << value;
  Logger<"off", NullSink>::Info() << value;
  Batched::flush();
  return Packets::poll() + Packets::dropped();
}
