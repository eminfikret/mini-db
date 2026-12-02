#include "minidb/table.hpp"

#include "minidb/row.hpp"
#include "minidb/statement.hpp"

#include <iostream>

namespace minidb {
namespace {
void execute_insert(Table& table, const Row& row) {
    table.rows.push_back(row);
}

void execute_select(const Table &table) {
    for (const Row& row : table.rows) {
        std::cout << "(" << row.id << ", " 
            << row.username << ", "
            << row.email << ")" << '\n';
    }
}
} // namespace

void execute_statement(Table &table, const Statement &statement) {
    switch (statement.type) {
        case StatementType::Insert:
            execute_insert(table, statement.row);
            break;
        case StatementType::Select:
            execute_select(table);
            break;
    }
}
} // namespace minidb