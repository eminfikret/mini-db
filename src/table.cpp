#include "minidb/table.hpp"

#include "minidb/row.hpp"
#include "minidb/statement.hpp"

#include <ostream>

namespace minidb {
namespace {
void execute_insert(Table& table, const Row& row) {
    table.rows.push_back(row);
}

void execute_select(const Table& table, std::ostream& out) {
    for (const Row& row : table.rows) {
        out << "(" << row.id << ", " 
            << row.username << ", "
            << row.email << ")" << '\n';
    }
}
} // namespace

void execute_statement(Table& table, const Statement& statement, std::ostream& out) {
    switch (statement.type) {
        case StatementType::Insert:
            execute_insert(table, statement.row);
            break;
        case StatementType::Select:
            execute_select(table, out);
            break;
    }
}
} // namespace minidb