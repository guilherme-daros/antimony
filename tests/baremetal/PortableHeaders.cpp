// The logger headers that must already build without an operating system. The list grows as the port goes on.
#include "logger/Level.hpp"
#include "logger/platform/Concept.hpp"
#include "logger/wire/Format.hpp"

namespace {
struct BoardLock {
  void lock() {}
  void unlock() {}
};
struct Board {
  using Lock = BoardLock;
  static auto context_id() -> unsigned { return 0; }
};
}  // namespace

static_assert(sb::logger::platform::Platform<Board>);
static_assert(sizeof(sb::logger::wire::PacketHeader) == 6);
static_assert(sizeof(sb::logger::wire::MetadataEntry) == 108);
