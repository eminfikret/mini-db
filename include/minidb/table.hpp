#ifndef MINIDB_TABLE_HPP
#define MINIDB_TABLE_HPP

#include "minidb/row.hpp"
#include "minidb/statement.hpp"

#include <vector>

namespace minidb {
struct Table {
    std::vector<Row> rows;
};

void execute_statement(Table& table, const Statement& statement);
} // namespace minidb
#endif