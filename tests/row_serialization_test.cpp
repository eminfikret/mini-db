#include "minidb/row_serialization.hpp"

#include "minidb/row.hpp"

#include <array>
#include <cstddef>
#include <gtest/gtest.h>
#include <string>

TEST(RowSerialization, RowSizeIs293) { ASSERT_EQ(minidb::row_size, 293u); }

TEST(RowSerialization, GoldenBytes) {
    std::array<std::byte, minidb::row_size> actual{};
    actual.fill(std::byte{255});

    const minidb::Row row{.id = 258, .username = "ann", .email = "a@b.cd"};
    minidb::serialize_row(row, actual);

    std::array<std::byte, minidb::row_size> expected{};
    expected[0] = std::byte{2};
    expected[1] = std::byte{1};
    expected[4] = std::byte{3};
    expected[5] = std::byte{'a'};
    expected[6] = std::byte{'n'};
    expected[7] = std::byte{'n'};
    expected[37] = std::byte{6};
    expected[38] = std::byte{'a'};
    expected[39] = std::byte{'@'};
    expected[40] = std::byte{'b'};
    expected[41] = std::byte{'.'};
    expected[42] = std::byte{'c'};
    expected[43] = std::byte{'d'};

    EXPECT_EQ(actual, expected);
}

TEST(RowSerialization, RoundTripKeepsAllFields) {
    const minidb::Row row{.id = 1, .username = "alice", .email = "alice@example.com"};

    std::array<std::byte, minidb::row_size> bytes{};
    minidb::serialize_row(row, bytes);

    const minidb::Row back{minidb::deserialize_row(bytes)};

    EXPECT_EQ(row.id, back.id);
    EXPECT_EQ(row.username, back.username);
    EXPECT_EQ(row.email, back.email);
}

TEST(RowSerialization, RoundTripAtMaxLengths) {
    const minidb::Row row{.id = minidb::max_id,
                          .username = std::string(minidb::max_username_length, 'x'),
                          .email = std::string(minidb::max_email_length, 'y')};

    std::array<std::byte, minidb::row_size> bytes{};
    minidb::serialize_row(row, bytes);

    const minidb::Row back{minidb::deserialize_row(bytes)};

    EXPECT_EQ(row.id, back.id);
    EXPECT_EQ(row.username, back.username);
    EXPECT_EQ(row.email, back.email);
}
