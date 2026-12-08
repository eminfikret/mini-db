#ifndef MINIDB_ROW_SERIALIZATION_HPP
#define MINIDB_ROW_SERIALIZATION_HPP

#include "minidb/row.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace minidb {
constexpr std::size_t row_size{sizeof(std::uint32_t) + sizeof(std::byte) + max_username_length +
                               sizeof(std::byte) + max_email_length};

void serialize_row(const Row& row, std::span<std::byte> destination);
[[nodiscard]] Row deserialize_row(std::span<const std::byte> source);
} // namespace minidb
#endif
