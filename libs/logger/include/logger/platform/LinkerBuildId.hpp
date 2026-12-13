#ifndef SB_LOGGER_PLATFORM_LINKER_BUILD_ID_HPP
#define SB_LOGGER_PLATFORM_LINKER_BUILD_ID_HPP

// The build ID of a firmware image linked with platform/sb_logger.ld, for a platform's build_id().
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

extern "C" const char sb_build_id_note[];

namespace sb::logger::platform {

inline auto linker_build_id() -> std::string_view {
  // A note is the sizes of its name and value, its type, the name "GNU", then the ID.
  std::uint32_t size = 0;
  std::memcpy(&size, sb_build_id_note + 4, sizeof(size));
  return {sb_build_id_note + 16, size};
}

}  // namespace sb::logger::platform

#endif  // SB_LOGGER_PLATFORM_LINKER_BUILD_ID_HPP
