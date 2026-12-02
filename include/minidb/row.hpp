#ifndef MINIDB_ROW_HPP
#define MINIDB_ROW_HPP

#include <string>
#include <cstdint>
#include <cstddef>
#include <limits>

namespace minidb {
constexpr std::int64_t max_id = std::numeric_limits<std::uint32_t>::max();
constexpr std::size_t max_username_length = 32;
constexpr std::size_t max_email_length = 255;

struct Row {
    std::uint32_t id;
    std::string username;
    std::string email;
};
} // namespace minidb
#endif