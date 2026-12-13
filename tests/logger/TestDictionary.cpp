#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <vector>

#include "Dictionary.hpp"

using namespace sb::logger;

namespace {

// A minimal ELF image with the given sections.
template <typename Header, typename Section>
auto elf_image(unsigned char elf_class, const std::vector<std::pair<std::string, std::string>>& sections) -> std::string {
  std::string names{'\0'};
  std::vector<Section> headers(1);
  std::string body;

  const auto add = [&](const std::string& name, const std::string& contents) {
    Section section{};
    section.sh_name = static_cast<std::uint32_t>(names.size());
    names += name + '\0';
    section.sh_type = SHT_PROGBITS;
    section.sh_offset = sizeof(Header) + body.size();
    section.sh_size = contents.size();
    body += contents;
    headers.push_back(section);
  };
  for (const auto& [name, contents] : sections) add(name, contents);

  const std::size_t name_table = headers.size();
  add(".shstrtab", "");
  headers.back().sh_size = names.size();
  body += names;

  Header header{};
  std::memcpy(header.e_ident, ELFMAG, SELFMAG);
  header.e_ident[EI_CLASS] = elf_class;
  header.e_ident[EI_DATA] = ELFDATA2LSB;
  header.e_shoff = sizeof(Header) + body.size();
  header.e_shentsize = sizeof(Section);
  header.e_shnum = static_cast<std::uint16_t>(headers.size());
  header.e_shstrndx = static_cast<std::uint16_t>(name_table);

  std::string image{reinterpret_cast<const char*>(&header), sizeof(header)};
  image += body;
  image.append(reinterpret_cast<const char*>(headers.data()), headers.size() * sizeof(Section));
  return image;
}

auto sample_sections() -> std::vector<std::pair<std::string, std::string>> {
  constexpr wire::MetadataEntry entries[] = {{"net", "I", 0}, {"disk", "E", wire::kHasTimestamp}};
  std::string note{"\4\0\0\0\3\0\0\0\3\0\0\0GNU\0\xAA\xBB\xCC\0", 20};
  return {{"sb_defmt", std::string{reinterpret_cast<const char*>(entries), sizeof(entries)}},
          {"sb_defmt_str", std::string{"hello\0", 6}},
          {".note.gnu.build-id", note}};
}

void expect_sample(const tools::Dictionary& dictionary) {
  EXPECT_EQ(dictionary.build_id, "\xAA\xBB\xCC");
  EXPECT_EQ(dictionary.strings, (std::string{"hello\0", 6}));
  ASSERT_EQ(dictionary.entries.size(), 2U);
  EXPECT_EQ(dictionary.entries.at(0).domain, "net");
  EXPECT_EQ(dictionary.entries.at(1).level, "E");
  EXPECT_EQ(dictionary.entries.at(1).flags, wire::kHasTimestamp);
}

}  // namespace

TEST(DictionaryTest, ReadsElf32AndElf64) {
  std::string error;
  const auto narrow = tools::read_elf(elf_image<Elf32_Ehdr, Elf32_Shdr>(ELFCLASS32, sample_sections()), error);
  ASSERT_TRUE(narrow.has_value()) << error;
  expect_sample(*narrow);
  const auto wide = tools::read_elf(elf_image<Elf64_Ehdr, Elf64_Shdr>(ELFCLASS64, sample_sections()), error);
  ASSERT_TRUE(wide.has_value()) << error;
  expect_sample(*wide);
}

TEST(DictionaryTest, RoundTripsThroughAFile) {
  std::string error;
  auto dictionary = tools::read_elf(elf_image<Elf32_Ehdr, Elf32_Shdr>(ELFCLASS32, sample_sections()), error);
  ASSERT_TRUE(dictionary.has_value()) << error;
  dictionary->files[wire::file_hash("main.cpp")] = "main.cpp";

  const auto loaded = tools::read_dictionary(tools::write_dictionary(*dictionary), error);
  ASSERT_TRUE(loaded.has_value()) << error;
  expect_sample(*loaded);
  EXPECT_EQ(loaded->files.at(wire::file_hash("main.cpp")), "main.cpp");
}

TEST(DictionaryTest, RefusesDamagedInput) {
  std::string error;
  const std::string image = elf_image<Elf64_Ehdr, Elf64_Shdr>(ELFCLASS64, sample_sections());
  // Every truncation is refused or read within bounds (run under AddressSanitizer in CI).
  for (std::size_t size = 0; size < image.size(); ++size) {
    tools::read_elf(std::string_view{image}.substr(0, size), error);
  }
  EXPECT_FALSE(tools::read_elf("not an elf file at all", error).has_value());

  const std::string file = tools::write_dictionary(*tools::read_elf(image, error));
  for (std::size_t size = 0; size < file.size(); ++size) {
    EXPECT_FALSE(tools::read_dictionary(std::string_view{file}.substr(0, size), error).has_value()) << size;
  }
  std::string damaged = file;
  damaged[damaged.size() / 2] ^= 1;
  EXPECT_FALSE(tools::read_dictionary(damaged, error).has_value());
  EXPECT_EQ(error, "the dictionary file is damaged");
}
