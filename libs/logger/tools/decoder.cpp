#include <algorithm>
#include <cstdint>
#include <cstring>
#include <format>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Decode.hpp"
#include "Dictionary.hpp"
#include "logger/framing/Cobs.hpp"
#include "logger/wire/Format.hpp"

namespace {

using sb::logger::tools::Dictionary;

void print_record(sb::logger::wire::PacketHeader header, std::string_view arguments, const Dictionary& dictionary,
                  std::string_view prefix) {
  header.log_id = sb::logger::wire::little_endian(header.log_id);
  header.file_hash = sb::logger::wire::little_endian(header.file_hash);
  header.line = sb::logger::wire::little_endian(header.line);

  const auto it = dictionary.entries.find(header.log_id);
  const bool known = it != dictionary.entries.end();

  std::string stamp;
  if (known && (it->second.flags & sb::logger::wire::kHasTimestamp) != 0 && arguments.size() >= sizeof(uint32_t)) {
    uint32_t ms = 0;
    std::memcpy(&ms, arguments.data(), sizeof(ms));
    ms = sb::logger::wire::little_endian(ms);
    stamp = std::format("[{:>6}.{:03}] ", ms / 1000, ms % 1000);
    arguments.remove_prefix(sizeof(ms));
  }

  const std::string decoded = sb::logger::tools::decode_payload(arguments, dictionary.strings);
  const auto name = dictionary.files.find(header.file_hash);
  const std::string file = name != dictionary.files.end() ? name->second : std::format("#{:08x}", header.file_hash);

  if (known) {
    std::cout << prefix << stamp << "[" << it->second.domain << "] [" << it->second.level << "] " << file << ":"
              << header.line << " -> " << decoded << std::endl;
  } else {
    std::cout << prefix << "[UNKNOWN_ID: 0x" << std::hex << header.log_id << std::dec << "] " << file << ":" << header.line
              << " -> " << decoded << std::endl;
  }
}

constexpr std::string_view kUsage =
    "Usage: decoder (--elf <program> | --dict <dictionary>) [--src <source_dir>]... [--log <binary_log_file>]\n"
    "       decoder --elf <program> [--src <source_dir>]... --write-dict <dictionary>";

auto load_dictionary(const std::string& elf_path, const std::string& dict_path) -> std::optional<Dictionary> {
  const std::string& path = elf_path.empty() ? dict_path : elf_path;
  const auto contents = sb::logger::tools::read_file(path);
  if (!contents) {
    std::cerr << "[decoder] Error: cannot open " << path << std::endl;
    return std::nullopt;
  }
  std::string error;
  auto dictionary = elf_path.empty() ? sb::logger::tools::read_dictionary(*contents, error)
                                     : sb::logger::tools::read_elf(*contents, error);
  if (!dictionary) {
    std::cerr << "[decoder] Error: " << path << ": " << error << std::endl;
  }
  return dictionary;
}

}  // namespace

int main(int argc, char* argv[]) {
  std::string elf_path;
  std::string dict_path;
  std::string write_path;
  std::string log_path;
  std::vector<std::string> source_dirs;

  for (int i = 1; i < argc; ++i) {
    const std::string_view arg(argv[i]);
    if (arg == "--elf" && i + 1 < argc) {
      elf_path = argv[++i];
    } else if (arg == "--dict" && i + 1 < argc) {
      dict_path = argv[++i];
    } else if (arg == "--write-dict" && i + 1 < argc) {
      write_path = argv[++i];
    } else if (arg == "--log" && i + 1 < argc) {
      log_path = argv[++i];
    } else if (arg == "--src" && i + 1 < argc) {
      source_dirs.emplace_back(argv[++i]);
    } else {
      std::cerr << "[decoder] Error: unknown or incomplete argument: " << arg << "\n" << kUsage << std::endl;
      return 1;
    }
  }

  if (elf_path.empty() == dict_path.empty() || (!write_path.empty() && elf_path.empty())) {
    std::cerr << kUsage << std::endl;
    return 1;
  }

  auto dictionary = load_dictionary(elf_path, dict_path);
  if (!dictionary) {
    return 1;
  }
  for (const auto& folder : source_dirs) {
    if (!sb::logger::tools::add_sources(*dictionary, folder)) {
      std::cerr << "[decoder] Error: cannot read sources in " << folder << std::endl;
      return 1;
    }
  }

  if (!write_path.empty()) {
    std::ofstream out(write_path, std::ios::binary | std::ios::trunc);
    const std::string bytes = sb::logger::tools::write_dictionary(*dictionary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!out.flush()) {
      std::cerr << "[decoder] Error: cannot write " << write_path << std::endl;
      return 1;
    }
    return 0;
  }

  std::istream* input = &std::cin;
  std::ifstream log_file;
  if (!log_path.empty()) {
    log_file.open(log_path, std::ios::binary);
    if (!log_file.is_open()) {
      std::cerr << "[decoder] Error opening log file: " << log_path << std::endl;
      return 1;
    }
    input = &log_file;
  }

  std::cout << "--- [decoder] Streaming Decoded Logs ---" << std::endl;

  // Whether the sender's build matches the ELF file, as far as the stream has said.
  enum class Sender { Unknown, Matches, Differs, Unnamed };
  Sender sender = Sender::Unknown;
  size_t damaged = 0;

  std::string encoded;
  while (std::getline(*input, encoded, '\0')) {
    if (encoded.empty()) {
      continue;
    }
    const auto frame = sb::logger::tools::decode_frame(encoded);
    if (!frame) {
      ++damaged;
      std::cout << "--- damaged frame skipped ---" << std::endl;
      continue;
    }

    if (frame->type == sb::logger::wire::FrameType::Start) {
      if (frame->data.empty()) {
        continue;
      }
      if (static_cast<uint8_t>(frame->data[0]) != sb::logger::wire::kProtocolVersion) {
        std::cerr << "[decoder] Error: the sender speaks protocol " << int{static_cast<uint8_t>(frame->data[0])}
                  << ", this decoder " << int{sb::logger::wire::kProtocolVersion} << std::endl;
        return 1;
      }
      const std::string_view id = std::string_view{frame->data}.substr(1);
      const size_t compared = std::min(dictionary->build_id.size(), sb::logger::framing::kMaxBuildId);
      const Sender now = id.empty() || compared == 0         ? Sender::Unnamed
                         : id == std::string_view{dictionary->build_id}.substr(0, compared) ? Sender::Matches
                                                                          : Sender::Differs;
      if (now != sender) {
        sender = now;
        std::cout << (now == Sender::Matches   ? "--- build ID matches " + (elf_path.empty() ? dict_path : elf_path) + " ---"
                      : now == Sender::Differs ? "--- build ID mismatch: records are skipped until it matches ---"
                                               : "--- no build ID to compare ---")
                  << std::endl;
      }
      continue;
    }

    if (sender == Sender::Differs || frame->data.size() < sizeof(sb::logger::wire::PacketHeader)) {
      continue;
    }
    sb::logger::wire::PacketHeader header{};
    std::memcpy(&header, frame->data.data(), sizeof(header));
    print_record(header, std::string_view{frame->data}.substr(sizeof(header)), *dictionary,
                 sender == Sender::Matches ? "" : "[unverified] ");
  }

  if (damaged > 0) {
    std::cerr << "[decoder] " << damaged << " damaged frame(s) skipped" << std::endl;
  }
  return 0;
}
