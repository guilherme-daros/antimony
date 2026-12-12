// The records and build announcements in a binary stream.
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "Decode.hpp"

namespace test {

inline auto frames_in(std::string_view stream) -> std::vector<sb::logger::tools::Frame> {
  std::vector<sb::logger::tools::Frame> frames;
  while (!stream.empty()) {
    const auto end = stream.find('\0');
    if (end == std::string_view::npos) break;
    if (auto frame = sb::logger::tools::decode_frame(stream.substr(0, end))) frames.push_back(*std::move(frame));
    stream.remove_prefix(end + 1);
  }
  return frames;
}

// Each record is a PacketHeader followed by its arguments.
inline auto records_in(std::string_view stream) -> std::vector<std::string> {
  std::vector<std::string> records;
  for (auto& frame : frames_in(stream)) {
    if (frame.type == sb::logger::wire::FrameType::Record) records.push_back(std::move(frame.data));
  }
  return records;
}

}  // namespace test
