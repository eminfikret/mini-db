#ifndef MINIDB_STATEMENT_HPP
#define MINIDB_STATEMENT_HPP

#include "minidb/row.hpp"

#include <string>

namespace minidb {
enum class StatementType { 
    Insert,
    Select
};

struct Statement {
    StatementType type;
    Row row;
};

enum class PrepareOutcome {
    Success,
    Unrecognized,
    SyntaxError,
    StringTooLong,
    IdNotPositive
};

struct PrepareResult {
    PrepareOutcome outcome;
    Statement statement;
};

[[nodiscard]] PrepareResult prepare_statement(const std::string& line);
} // namespace minidb
#endif
