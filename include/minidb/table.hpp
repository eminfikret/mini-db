#ifndef MINIDB_TABLE_HPP
#define MINIDB_TABLE_HPP

#include "minidb/page.hpp"
#include "minidb/row_serialization.hpp"
#include "minidb/statement.hpp"

#include <cstddef>
#include <ostream>
#include <vector>

namespace minidb {
constexpr std::size_t rows_per_page{page_size / row_size};
constexpr std::size_t max_pages{100};
constexpr std::size_t max_rows{rows_per_page * max_pages};

static_assert(rows_per_page >= 1, "a row must fit in one page");

struct Table {
    std::size_t num_rows{};
    std::vector<Page> pages{};
};

enum class ExecuteOutcome { Success, TableFull };

[[nodiscard]] ExecuteOutcome execute_statement(Table& table, const Statement& statement,
                                               std::ostream& out);
} // namespace minidb
#endif