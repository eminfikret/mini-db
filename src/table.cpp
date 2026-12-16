#include "minidb/table.hpp"

#include "minidb/page.hpp"
#include "minidb/row.hpp"
#include "minidb/row_serialization.hpp"
#include "minidb/statement.hpp"

#include <cassert>
#include <cstddef>
#include <ostream>
#include <span>

namespace minidb {
namespace {
[[nodiscard]] std::size_t page_number(std::size_t row_number) { return row_number / rows_per_page; }

[[nodiscard]] std::size_t byte_offset(std::size_t row_number) {
    return (row_number % rows_per_page) * row_size;
}

void execute_select(const Table& table, std::ostream& out) {
    for (std::size_t row_number = 0; row_number < table.num_rows(); row_number++) {
        const Row row = table.row_at(row_number);
        out << "(" << row.id << ", " << row.username << ", " << row.email << ")" << '\n';
    }
}
} // namespace
Table::Table(std::size_t num_pages) : max_rows_{num_pages * rows_per_page} {}

std::size_t Table::num_rows() const { return num_rows_; }

ExecuteOutcome Table::insert(const Row& row) {
    if (num_rows_ >= max_rows_) {
        return ExecuteOutcome::TableFull;
    }

    if (page_number(num_rows_) >= pages_.size()) {
        pages_.push_back({});
    }

    Page& page = pages_.back();
    serialize_row(row, std::span{page}.subspan(byte_offset(num_rows_), row_size));

    num_rows_++;
    return ExecuteOutcome::Success;
}

Row Table::row_at(std::size_t row_number) const {
    assert(row_number < num_rows_);

    const Page& page = pages_.at(page_number(row_number));

    std::span<const std::byte> row_bytes =
        std::span{page}.subspan(byte_offset(row_number), row_size);

    return deserialize_row(row_bytes);
}

ExecuteOutcome execute_statement(Table& table, const Statement& statement, std::ostream& out) {
    switch (statement.type) {
        case StatementType::Insert:
            return table.insert(statement.row);
        case StatementType::Select:
            execute_select(table, out);
            return ExecuteOutcome::Success;
    }
}
} // namespace minidb