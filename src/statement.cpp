#include "minidb/statement.hpp"

#include <sstream>
#include <cstdint>

namespace minidb {
namespace {
PrepareResult prepare_insert(std::istringstream& input) {
    PrepareResult result{};
    result.statement.type = StatementType::Insert;

    std::int64_t id{};
    if (!(input >> id >> result.statement.row.username >> result.statement.row.email)) {
        result.outcome = PrepareOutcome::SyntaxError;
        return result;
    }

    std::string other{};
    if (input >> other) {
        result.outcome = PrepareOutcome::SyntaxError;
        return result;
    }

    if (id <= 0) {
        result.outcome = PrepareOutcome::IdNotPositive;
        return result;
    }
    
    if (id > max_id) {
        result.outcome = PrepareOutcome::SyntaxError;
        return result;
    }

    if (result.statement.row.username.length() > max_username_length) {
        result.outcome = PrepareOutcome::StringTooLong;
        return result;
    }

    if (result.statement.row.email.length() > max_email_length) {
        result.outcome = PrepareOutcome::StringTooLong;
        return result;
    }
    
    result.statement.row.id = static_cast<std::uint32_t>(id);
    result.outcome = PrepareOutcome::Success;
    return result;
}
} // namespace

[[nodiscard]] PrepareResult prepare_statement(const std::string& line) {
    PrepareResult result{};

    std::istringstream input{line};
    std::string type{};

    if (!(input >> type)) {
        result.outcome = PrepareOutcome::Unrecognized;
        return result;
    }

    if (type == "insert") {
        result = prepare_insert(input);
        return result;
    }

    if (line == "select") {
        result.outcome = PrepareOutcome::Success;
        result.statement.type = StatementType::Select;
        return result;
    }
    
    result.outcome = PrepareOutcome::Unrecognized;
    return result;
}
} // namespace minidb