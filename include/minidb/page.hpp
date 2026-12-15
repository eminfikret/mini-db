#ifndef MINIDB_PAGE_HPP
#define MINIDB_PAGE_HPP

#include <array>
#include <cstddef>

namespace minidb {
constexpr std::size_t page_size{4096};
using Page = std::array<std::byte, page_size>;

static_assert(sizeof(Page) == page_size, "a page must be exactly page_size bytes");
} // namespace minidb
#endif
