#ifndef MINIDB_TABLE_HPP
#define MINIDB_TABLE_HPP

#include "minidb/file.hpp"
#include "minidb/page.hpp"
#include "minidb/row.hpp"
#include "minidb/row_serialization.hpp"
#include "minidb/statement.hpp"

#include <cstddef>
#include <ostream>
#include <string>
#include <vector>

namespace minidb {
constexpr std::size_t rows_per_page{page_size / row_size};
constexpr std::size_t max_pages{100};

static_assert(rows_per_page >= 1, "a row must fit in one page");

enum class ExecuteOutcome { Success, TableFull };

class Table {
  public:
    explicit Table(const std::string& file_path, std::size_t num_pages);
    [[nodiscard]] std::size_t num_rows() const;
    [[nodiscard]] ExecuteOutcome insert(const Row& row);
    // row_number must be below num_rows()
    [[nodiscard]] Row row_at(std::size_t row_number) const;
    void close();

  private:
    std::size_t max_rows_;
    File file_;
    std::size_t num_rows_;
    std::vector<Page> pages_{};
};

[[nodiscard]] ExecuteOutcome execute_statement(Table& table, const Statement& statement,
                                               std::ostream& out);
} // namespace minidb
#endif