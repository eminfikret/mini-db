#include "minidb/table.hpp"

#include "minidb/page.hpp"
#include "minidb/row.hpp"
#include "minidb/row_serialization.hpp"
#include "minidb/statement.hpp"

#include <cstddef>
#include <ostream>
#include <span>

namespace minidb {
namespace {
[[nodiscard]] std::size_t page_number(std::size_t row_number) { return row_number / rows_per_page; }

[[nodiscard]] std::size_t byte_offset(std::size_t row_number) {
    return (row_number % rows_per_page) * row_size;
}

[[nodiscard]] ExecuteOutcome execute_insert(Table& table, const Row& row) {
    if (table.num_rows >= max_rows) {
        return ExecuteOutcome::TableFull;
    }

    if (page_number(table.num_rows) >= table.pages.size()) {
        table.pages.push_back({});
    }

    Page& page = table.pages.back();
    serialize_row(row, std::span{page}.subspan(byte_offset(table.num_rows), row_size));

    table.num_rows++;
    return ExecuteOutcome::Success;
}

void execute_select(const Table& table, std::ostream& out) {
    for (std::size_t row_number = 0; row_number < table.num_rows; row_number++) {
        const Page& page = table.pages.at(page_number(row_number));

        std::span<const std::byte> row_bytes =
            std::span{page}.subspan(byte_offset(row_number), row_size);

        const Row row = deserialize_row(row_bytes);
        out << "(" << row.id << ", " << row.username << ", " << row.email << ")" << '\n';
    }
}
} // namespace

ExecuteOutcome execute_statement(Table& table, const Statement& statement, std::ostream& out) {
    switch (statement.type) {
        case StatementType::Insert:
            return execute_insert(table, statement.row);
        case StatementType::Select:
            execute_select(table, out);
            return ExecuteOutcome::Success;
    }
}
} // namespace minidb