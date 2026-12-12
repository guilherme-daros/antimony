#include <elf.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "Decode.hpp"
#include "logger/wire/Format.hpp"

namespace {

struct Metadata {
  std::string domain;
  std::string level;
  uint8_t flags{0};
};

// The names behind the file hashes, taken from the source folders.
using FileNames = std::map<uint32_t, std::string>;

void add_sources(FileNames& names, const std::string& folder) {
  std::error_code error;
  for (auto it = std::filesystem::recursive_directory_iterator(folder, error);
       !error && it != std::filesystem::recursive_directory_iterator(); it.increment(error)) {
    if (it->is_regular_file()) {
      const std::string name = it->path().filename().string();
      names.emplace(sb::logger::wire::file_hash(name), name);
    }
  }
  if (error) {
    std::cerr << "[decoder] Warning: cannot read sources in " << folder << ": " << error.message() << std::endl;
  }
}

struct ElfSymbols {
  std::map<uintptr_t, Metadata> metadata;
  std::string str_table;
};

auto parse_elf(const std::string& elf_path) -> ElfSymbols {
  ElfSymbols result;

  int fd = open(elf_path.c_str(), O_RDONLY);
  if (fd < 0) {
    std::cerr << "[decoder] Error: cannot open ELF file: " << elf_path << std::endl;
    return result;
  }

  struct stat st {};
  if (fstat(fd, &st) < 0) {
    close(fd);
    return result;
  }

  void* map_addr = mmap(nullptr, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
  if (map_addr == MAP_FAILED) {
    close(fd);
    return result;
  }

  auto* ehdr = reinterpret_cast<const Elf64_Ehdr*>(map_addr);
  if (memcmp(ehdr->e_ident, ELFMAG, SELFMAG) != 0 || ehdr->e_ident[EI_CLASS] != ELFCLASS64) {
    std::cerr << "[decoder] Error: Invalid 64-bit ELF binary." << std::endl;
    munmap(map_addr, st.st_size);
    close(fd);
    return result;
  }

  auto* shdr = reinterpret_cast<const Elf64_Shdr*>(static_cast<const char*>(map_addr) + ehdr->e_shoff);
  const char* shstrtab = static_cast<const char*>(map_addr) + shdr[ehdr->e_shstrndx].sh_offset;

  const Elf64_Shdr* target_sec = nullptr;
  const Elf64_Shdr* str_sec = nullptr;
  for (size_t i = 0; i < ehdr->e_shnum; ++i) {
    const char* sec_name = shstrtab + shdr[i].sh_name;
    if (strcmp(sec_name, "sb_defmt") == 0) {
      target_sec = &shdr[i];
    } else if (strcmp(sec_name, "sb_defmt_str") == 0) {
      str_sec = &shdr[i];
    }
  }

  if (!target_sec) {
    std::cerr << "[decoder] Warning: sb_defmt section not found in " << elf_path << std::endl;
  } else {
    const auto* entries = reinterpret_cast<const sb::logger::wire::MetadataEntry*>(
        static_cast<const char*>(map_addr) + target_sec->sh_offset);
    const size_t count = target_sec->sh_size / sizeof(sb::logger::wire::MetadataEntry);

    for (size_t i = 0; i < count; ++i) {
      Metadata meta;
      meta.domain = std::string(entries[i].domain);
      meta.level = std::string(entries[i].level);
      meta.flags = entries[i].flags;

      result.metadata[i] = meta;
    }
  }

  if (str_sec && str_sec->sh_offset + str_sec->sh_size <= static_cast<size_t>(st.st_size)) {
    result.str_table.assign(static_cast<const char*>(map_addr) + str_sec->sh_offset, str_sec->sh_size);
  }

  munmap(map_addr, st.st_size);
  close(fd);
  return result;
}

}  // namespace

int main(int argc, char* argv[]) {
  std::string elf_path;
  std::string log_path;
  FileNames file_names;

  for (int i = 1; i < argc; ++i) {
    std::string_view arg(argv[i]);
    if (arg == "--elf" && i + 1 < argc) {
      elf_path = argv[++i];
    } else if (arg == "--log" && i + 1 < argc) {
      log_path = argv[++i];
    } else if (arg == "--src" && i + 1 < argc) {
      add_sources(file_names, argv[++i]);
    }
  }

  if (elf_path.empty()) {
    std::cerr << "Usage: decoder --elf <binary_elf> [--src <source_dir>]... [--log <binary_log_file>]" << std::endl;
    return 1;
  }

  auto elf_symbols = parse_elf(elf_path);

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

  while (input->good() && !input->eof()) {
    sb::logger::wire::PacketHeader header{};
    input->read(reinterpret_cast<char*>(&header), sizeof(header));
    if (input->gcount() < static_cast<std::streamsize>(sizeof(header))) {
      break;
    }

    header.log_id = sb::logger::wire::little_endian(header.log_id);
    header.file_hash = sb::logger::wire::little_endian(header.file_hash);
    header.line = sb::logger::wire::little_endian(header.line);
    header.payload_len = sb::logger::wire::little_endian(header.payload_len);

    std::vector<char> payload(header.payload_len);
    if (header.payload_len > 0) {
      input->read(payload.data(), header.payload_len);
      if (input->gcount() < header.payload_len) {
        break;
      }
    }
    std::string_view arguments(payload.data(), payload.size());

    const uintptr_t log_id = header.log_id;
    const auto it = elf_symbols.metadata.find(log_id);
    const bool known = it != elf_symbols.metadata.end();

    std::string stamp;
    if (known && (it->second.flags & sb::logger::wire::kHasTimestamp) != 0 && arguments.size() >= sizeof(uint32_t)) {
      uint32_t ms = 0;
      std::memcpy(&ms, arguments.data(), sizeof(ms));
      ms = sb::logger::wire::little_endian(ms);
      stamp = std::format("[{:>6}.{:03}] ", ms / 1000, ms % 1000);
      arguments.remove_prefix(sizeof(ms));
    }

    const std::string decoded = sb::logger::tools::decode_payload(arguments, elf_symbols.str_table);
    const auto name = file_names.find(header.file_hash);
    const std::string file =
        name != file_names.end() ? name->second : std::format("#{:08x}", header.file_hash);

    if (known) {
      std::cout << stamp << "[" << it->second.domain << "] [" << it->second.level << "] " << file << ":" << header.line
                << " -> " << decoded << std::endl;
    } else {
      std::cout << "[UNKNOWN_ID: 0x" << std::hex << log_id << std::dec << "] " << file << ":" << header.line << " -> "
                << decoded << std::endl;
    }
  }

  return 0;
}
