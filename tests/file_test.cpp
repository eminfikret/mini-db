#include "minidb/file.hpp"

#include <array>
#include <cstddef>
#include <filesystem>
#include <gtest/gtest.h>
#include <string>
#include <system_error>

namespace {
[[nodiscard]] std::string fresh_file_path(const std::string& file_name) {
    std::filesystem::remove(file_name);
    return file_name;
}
} // namespace

TEST(File, ReadsBackWhatWasWritten) {
    const std::string file_name = fresh_file_path("reads_back.bin");
    minidb::File file{file_name};

    constexpr std::size_t offset{4096};

    const std::array<std::byte, 3> expected{std::byte{1}, std::byte{2}, std::byte{3}};
    file.write_at(offset, expected);

    std::array<std::byte, 3> actual{};
    file.read_at(offset, actual);

    EXPECT_EQ(actual, expected);
}

TEST(File, SizeEndsAtTheLastWrittenByte) {
    const std::string file_name = fresh_file_path("size_ends.bin");
    minidb::File file{file_name};

    ASSERT_EQ(file.size(), std::size_t{0});

    constexpr std::size_t offset{4096};

    const std::array<std::byte, 3> bytes{std::byte{1}, std::byte{2}, std::byte{3}};
    file.write_at(offset, bytes);

    EXPECT_EQ(file.size(), std::size_t{4099});
}

TEST(File, OpeningADirectoryThrows) { EXPECT_THROW(minidb::File{"."}, std::system_error); }
