#ifndef SB_LOGGER_FRAMING_COBS_HPP
#define SB_LOGGER_FRAMING_COBS_HPP

// Frames binary records, and says which build sent them: before the first one, and again once ResendMs have passed,
// so that a receiver which joins late can still check. Nothing is sent while nothing is logged.
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

#include "logger/wire/Frame.hpp"

namespace sb::logger::framing {

inline constexpr std::size_t kMaxBuildId = 32;

namespace detail {
// When a build was last announced on a transport. Outside Cobs, so that its options do not split it.
template <typename Shared>
struct Schedule {
  static inline std::uint64_t last_ms = 0;
  static inline bool started = false;
};
}  // namespace detail

// Shared is one type per transport, so that every sink on a transport shares one schedule. The caller must be the
// transport's only user, as inside Link::with_transport.
template <std::uint32_t ResendMs, std::size_t MaxRecord>
struct Cobs {
  // A start frame, with a zero before it to end whatever noise preceded it, then the record's frame.
  static constexpr auto max_output(std::size_t record) -> std::size_t {
    return 1 + wire::max_frame_size(1 + kMaxBuildId) + wire::max_frame_size(record);
  }

  template <typename Shared, typename Platform, typename Write>
  static void emit(std::string_view record, Write&& write) {
    announce<Shared, Platform>(write);
    char frame[wire::max_frame_size(MaxRecord)];
    write(std::string_view{frame, wire::encode_frame(wire::FrameType::Record, record, frame)});
  }

 private:
  template <typename Shared, typename Platform, typename Write>
  static void announce(Write&& write) {
    const std::uint64_t now = Platform::uptime_ms();
    using Last = detail::Schedule<Shared>;
    if (Last::started && now - Last::last_ms < ResendMs) {
      return;
    }
    Last::started = true;
    Last::last_ms = now;

    char content[1 + kMaxBuildId] = {static_cast<char>(wire::kProtocolVersion)};
    std::size_t length = 1;
    if constexpr (requires { Platform::build_id(); }) {
      const std::string_view id = Platform::build_id();
      const std::size_t count = id.size() < kMaxBuildId ? id.size() : kMaxBuildId;
      if (count > 0) std::memcpy(content + 1, id.data(), count);
      length += count;
    }

    char frame[1 + wire::max_frame_size(1 + kMaxBuildId)] = {0};
    const std::size_t size = 1 + wire::encode_frame(wire::FrameType::Start, {content, length}, frame + 1);
    write(std::string_view{frame, size});
  }
};

}  // namespace sb::logger::framing

#endif  // SB_LOGGER_FRAMING_COBS_HPP
