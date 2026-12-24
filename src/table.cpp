#include "minidb/table.hpp"

#include "minidb/page.hpp"
#include "minidb/row.hpp"
#include "minidb/row_serialization.hpp"
#include "minidb/statement.hpp"

#include <cassert>
#include <cstddef>
#include <ostream>
#include <span>
#include <stdexcept>
#include <string>

namespace minidb {
namespace {
[[noreturn]] void throw_damaged_file_error(const std::string& file_path) {
    throw std::runtime_error{"damaged database file '" + file_path + "'"};
}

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

[[nodiscard]] std::size_t rows_in_file(std::size_t file_size, std::size_t row_capacity,
                                       const std::string& file_path) {
    const std::size_t full_pages = file_size / page_size;
    const std::size_t leftover_bytes = file_size % page_size;

    if (leftover_bytes == 0 && file_size != 0) {
        throw_damaged_file_error(file_path);
    }

    if (leftover_bytes % row_size != 0) {
        throw_damaged_file_error(file_path);
    }

    const std::size_t row_count = full_pages * rows_per_page + leftover_bytes / row_size;

    if (row_count > row_capacity) {
        throw_damaged_file_error(file_path);
    }

    return row_count;
}

[[nodiscard]] std::size_t bytes_in_use(std::size_t page_index, std::size_t row_count) {
    const std::size_t last_page = page_number(row_count - 1);

    if (page_index != last_page) {
        return page_size;
    }

    const std::size_t page_rows = row_count - last_page * rows_per_page;
    return page_rows * row_size;
}
} // namespace
Table::Table(const std::string& file_path, std::size_t num_pages)
    : max_rows_{num_pages * rows_per_page}, file_{file_path},
      num_rows_{rows_in_file(file_.size(), max_rows_, file_path)} {
    const std::size_t pages_count{num_rows_ == 0 ? 0 : page_number(num_rows_ - 1) + 1};

    for (std::size_t page_index = 0; page_index < pages_count; page_index++) {
        pages_.push_back({});
        const std::size_t bytes = bytes_in_use(page_index, num_rows_);
        const std::span<std::byte> page_span = std::span{pages_.back()}.subspan(0, bytes);
        file_.read_at(page_index * page_size, page_span);
    }
}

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

void Table::close() {
    for (std::size_t page_index = 0; page_index < pages_.size(); page_index++) {
        const std::size_t bytes = bytes_in_use(page_index, num_rows_);
        const std::span<std::byte> page_span = std::span{pages_[page_index]}.subspan(0, bytes);
        file_.write_at(page_index * page_size, page_span);
    }

    file_.sync();
    file_.close();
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