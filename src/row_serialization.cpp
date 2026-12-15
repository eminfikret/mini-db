#include "minidb/row_serialization.hpp"

#include "minidb/row.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>

namespace minidb {
namespace {
constexpr std::size_t id_offset{};
constexpr std::size_t username_length_offset{id_offset + sizeof(std::uint32_t)};
constexpr std::size_t username_offset{username_length_offset + sizeof(std::byte)};
constexpr std::size_t email_length_offset{username_offset + max_username_length};
constexpr std::size_t email_offset{email_length_offset + sizeof(std::byte)};

static_assert(max_username_length <= std::numeric_limits<std::uint8_t>::max(),
              "a username length must fit in one byte");

static_assert(max_email_length <= std::numeric_limits<std::uint8_t>::max(),
              "an email length must fit in one byte");

static_assert(email_offset + max_email_length == row_size,
              "the row layout must add up to row_size");

} // namespace
void serialize_row(const Row& row, std::span<std::byte> destination) {
    std::ranges::fill(destination, std::byte{0});

    std::memcpy(destination.subspan(id_offset).data(), &row.id, sizeof(row.id));

    const auto username_length_byte = static_cast<std::byte>(row.username.size());
    destination[username_length_offset] = username_length_byte;

    std::memcpy(destination.subspan(username_offset).data(), row.username.data(),
                row.username.size());

    const auto email_length_byte = static_cast<std::byte>(row.email.size());
    destination[email_length_offset] = email_length_byte;

    std::memcpy(destination.subspan(email_offset).data(), row.email.data(), row.email.size());
}

Row deserialize_row(std::span<const std::byte> source) {
    Row row{};

    std::memcpy(&row.id, source.subspan(id_offset).data(), sizeof(row.id));

    const std::size_t username_length =
        std::to_integer<std::size_t>(source[username_length_offset]);

    row.username.resize(username_length);

    std::memcpy(row.username.data(), source.subspan(username_offset).data(), username_length);

    const std::size_t email_length = std::to_integer<std::size_t>(source[email_length_offset]);

    row.email.resize(email_length);

    std::memcpy(row.email.data(), source.subspan(email_offset).data(), email_length);

    return row;
}
} // namespace minidb
