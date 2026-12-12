#ifndef SB_LOGGER_TOOLS_DICTIONARY_HPP
#define SB_LOGGER_TOOLS_DICTIONARY_HPP

// Everything the decoder needs to know about one build: read from its ELF file, or from a dictionary file made from it.
#include <elf.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "logger/wire/Format.hpp"
#include "logger/wire/Frame.hpp"

namespace sb::logger::tools {

struct Metadata {
  std::string domain;
  std::string level;
  std::uint8_t flags{0};
};

struct Dictionary {
  std::string build_id;                        // empty when the program was linked without one
  std::map<std::uint32_t, Metadata> entries;   // by log_id
  std::string strings;                         // the contents of the deferred string section
  std::map<std::uint32_t, std::string> files;  // file name by its hash
};

// Records the names behind the file hashes of every file under folder. Returns false if the folder cannot be read.
inline auto add_sources(Dictionary& dictionary, const std::string& folder) -> bool {
  std::error_code error;
  for (auto it = std::filesystem::recursive_directory_iterator(folder, error);
       !error && it != std::filesystem::recursive_directory_iterator(); it.increment(error)) {
    if (it->is_regular_file()) {
      const std::string name = it->path().filename().string();
      dictionary.files.emplace(wire::file_hash(name), name);
    }
  }
  return !error;
}

namespace detail {

// A range of bytes that refuses to be read past its end.
inline auto slice(std::string_view bytes, std::uint64_t offset, std::uint64_t size) -> std::optional<std::string_view> {
  if (offset > bytes.size() || size > bytes.size() - offset) {
    return std::nullopt;
  }
  return bytes.substr(offset, size);
}

template <typename T>
auto load(std::string_view bytes, std::uint64_t offset) -> std::optional<T> {
  const auto part = slice(bytes, offset, sizeof(T));
  if (!part) {
    return std::nullopt;
  }
  T value;
  std::memcpy(&value, part->data(), sizeof(T));
  return value;
}

inline void add_entries(Dictionary& dictionary, std::string_view section) {
  for (std::uint32_t i = 0; (i + 1) * sizeof(wire::MetadataEntry) <= section.size(); ++i) {
    const auto entry = *load<wire::MetadataEntry>(section, i * sizeof(wire::MetadataEntry));
    const auto text = [](const char* field, std::size_t size) {
      return std::string{field, std::find(field, field + size, '\0')};
    };
    dictionary.entries[i] = {text(entry.domain, sizeof(entry.domain)), text(entry.level, sizeof(entry.level)),
                             entry.flags};
  }
}

// A note is the sizes of its name and value, its type, the name "GNU", then the ID.
inline auto build_id_of(std::string_view note) -> std::string {
  const auto name_size = load<std::uint32_t>(note, 0);
  const auto id_size = load<std::uint32_t>(note, 4);
  if (!name_size || !id_size || *name_size != 4) {
    return {};
  }
  const auto id = slice(note, 16, *id_size);
  return id ? std::string{*id} : std::string{};
}

template <typename Header, typename Section>
auto read_sections(std::string_view file, Dictionary& dictionary, std::string& error) -> bool {
  const auto header = load<Header>(file, 0);
  const auto section = [&](std::uint64_t index) {
    return load<Section>(file, header->e_shoff + index * header->e_shentsize);
  };
  const auto names = header ? section(header->e_shstrndx) : std::nullopt;
  if (!names) {
    error = "truncated ELF file";
    return false;
  }

  bool found = false;
  for (std::uint64_t i = 0; i < header->e_shnum; ++i) {
    const auto current = section(i);
    if (!current || current->sh_type == SHT_NOBITS) {
      continue;
    }
    const auto contents = slice(file, current->sh_offset, current->sh_size);
    const auto name_at = slice(file, names->sh_offset, names->sh_size);
    if (!contents || !name_at || current->sh_name >= name_at->size()) {
      continue;
    }
    const std::string_view name{name_at->data() + current->sh_name};

    if (name == "sb_defmt") {
      add_entries(dictionary, *contents);
      found = true;
    } else if (name == "sb_defmt_str") {
      dictionary.strings = *contents;
    } else if (name == ".note.gnu.build-id") {
      dictionary.build_id = build_id_of(*contents);
    }
  }
  if (!found) {
    error = "no sb_defmt section: the program has no binary logs, or its symbols were removed";
  }
  return found;
}

}  // namespace detail

// Reads a little-endian ELF32 or ELF64 image.
inline auto read_elf(std::string_view file, std::string& error) -> std::optional<Dictionary> {
  if (file.size() < EI_NIDENT || file.substr(0, SELFMAG) != std::string_view{ELFMAG, SELFMAG}) {
    error = "not an ELF file";
    return std::nullopt;
  }
  if (file[EI_DATA] != ELFDATA2LSB) {
    error = "only little-endian ELF files are supported";
    return std::nullopt;
  }
  Dictionary dictionary;
  const bool ok = file[EI_CLASS] == ELFCLASS32
                      ? detail::read_sections<Elf32_Ehdr, Elf32_Shdr>(file, dictionary, error)
                      : detail::read_sections<Elf64_Ehdr, Elf64_Shdr>(file, dictionary, error);
  if (!ok) {
    return std::nullopt;
  }
  return dictionary;
}

// --- The dictionary file ---
// "SBDICT", a format version, the fields below with little-endian lengths, and a CRC-16 of all of it.
inline constexpr std::string_view kDictionaryMagic = "SBDICT";
inline constexpr char kDictionaryVersion = 1;

namespace detail {

template <typename T>
void put(std::string& out, T value) {
  value = wire::little_endian(value);
  out.append(reinterpret_cast<const char*>(&value), sizeof(T));
}

inline void put_text(std::string& out, std::string_view text) {
  put(out, static_cast<std::uint32_t>(text.size()));
  out.append(text);
}

struct Reader {
  std::string_view bytes;
  bool ok = true;

  template <typename T>
  auto get() -> T {
    const auto value = load<T>(bytes, 0);
    ok = ok && value.has_value();
    bytes.remove_prefix(ok ? sizeof(T) : bytes.size());
    return ok ? wire::little_endian(*value) : T{};
  }

  auto text() -> std::string {
    const auto size = get<std::uint32_t>();
    ok = ok && size <= bytes.size();
    if (!ok) {
      return {};
    }
    std::string result{bytes.substr(0, size)};
    bytes.remove_prefix(size);
    return result;
  }
};

}  // namespace detail

inline auto write_dictionary(const Dictionary& dictionary) -> std::string {
  std::string out{kDictionaryMagic};
  out += kDictionaryVersion;
  detail::put_text(out, dictionary.build_id);
  detail::put_text(out, dictionary.strings);

  detail::put(out, static_cast<std::uint32_t>(dictionary.entries.size()));
  for (const auto& [id, entry] : dictionary.entries) {
    detail::put(out, id);
    detail::put(out, entry.flags);
    detail::put_text(out, entry.domain);
    detail::put_text(out, entry.level);
  }

  detail::put(out, static_cast<std::uint32_t>(dictionary.files.size()));
  for (const auto& [hash, name] : dictionary.files) {
    detail::put(out, hash);
    detail::put_text(out, name);
  }

  detail::put(out, wire::crc16(out));
  return out;
}

inline auto read_dictionary(std::string_view file, std::string& error) -> std::optional<Dictionary> {
  if (!file.starts_with(kDictionaryMagic) || file.size() < kDictionaryMagic.size() + 3) {
    error = "not a dictionary file";
    return std::nullopt;
  }
  const std::string_view checked = file.substr(0, file.size() - 2);
  if (detail::Reader{file.substr(checked.size())}.get<std::uint16_t>() != wire::crc16(checked)) {
    error = "the dictionary file is damaged";
    return std::nullopt;
  }
  if (checked[kDictionaryMagic.size()] != kDictionaryVersion) {
    error = "the dictionary was written by another version of the decoder";
    return std::nullopt;
  }

  detail::Reader reader{checked.substr(kDictionaryMagic.size() + 1)};
  Dictionary dictionary;
  dictionary.build_id = reader.text();
  dictionary.strings = reader.text();
  for (auto count = reader.get<std::uint32_t>(); count > 0 && reader.ok; --count) {
    const auto id = reader.get<std::uint32_t>();
    const auto flags = reader.get<std::uint8_t>();
    auto domain = reader.text();
    auto level = reader.text();
    dictionary.entries[id] = {std::move(domain), std::move(level), flags};
  }
  for (auto count = reader.get<std::uint32_t>(); count > 0 && reader.ok; --count) {
    const auto hash = reader.get<std::uint32_t>();
    dictionary.files[hash] = reader.text();
  }
  if (!reader.ok) {
    error = "the dictionary file is incomplete";
    return std::nullopt;
  }
  return dictionary;
}

inline auto read_file(const std::string& path) -> std::optional<std::string> {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    return std::nullopt;
  }
  return std::string{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
}

}  // namespace sb::logger::tools

#endif  // SB_LOGGER_TOOLS_DICTIONARY_HPP
