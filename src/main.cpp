#include <iostream>
#include <string>
#include <cstdint>
#include <sstream>
#include <limits>
#include <vector>

enum class MetaCommandResult { Exit, Unrecognized };

[[nodiscard]] MetaCommandResult do_meta_command(const std::string& line) {
    if (line == ".exit") {
        return MetaCommandResult::Exit;
    }

    return MetaCommandResult::Unrecognized;
}

enum class StatementType { Insert, Select };

constexpr std::int64_t max_id = std::numeric_limits<std::uint32_t>::max();
constexpr std::size_t max_username_length = 32;
constexpr std::size_t max_email_length = 255;

struct Row {
    std::uint32_t id;
    std::string username;
    std::string email;
};

struct Statement {
    StatementType type;
    Row row;
};

struct Table {
    std::vector<Row> rows;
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

[[nodiscard]] PrepareResult prepare_insert(std::istringstream& input) {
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

void execute_insert(Table& table, const Row& row) {
    table.rows.push_back(row);
}

void execute_select(const Table& table) {
    for (const Row& row : table.rows) {
        std::cout << "(" << row.id << ", " 
            << row.username << ", "
            << row.email << ")" << '\n';
    }
}

void execute_statement(Table& table, const Statement& statement) {
    switch (statement.type) {
        case StatementType::Insert:
            execute_insert(table, statement.row);
            break;
        case StatementType::Select:
            execute_select(table);
            break;
    }
}

int main() {
    Table table{};
    
    const std::string prompt = "db > ";
    std::cout << prompt;

    std::string line{};
    while (std::getline(std::cin, line)) {
        if (line.starts_with('.')) {
            MetaCommandResult result = do_meta_command(line);

            switch (result) {
                case MetaCommandResult::Exit:
                    return 0;
                case MetaCommandResult::Unrecognized:
                    std::cout << "Unrecognized command '" << line << "'." << '\n';
                    break;
            }
        } else {
            PrepareResult result = prepare_statement(line);

            switch (result.outcome) {
                case PrepareOutcome::Success:
                    execute_statement(table, result.statement);
                    std::cout << "Executed." << '\n';
                    break;
                case PrepareOutcome::IdNotPositive:
                    std::cout << "ID must be positive." << '\n';
                    break;
                case PrepareOutcome::StringTooLong:
                    std::cout << "String is too long." << '\n';
                    break;
                case PrepareOutcome::SyntaxError:
                    std::cout << "Syntax error. Could not parse statement." << '\n';
                    break;
                case PrepareOutcome::Unrecognized:
                    std::cout << "Unrecognized keyword at start of '" << line << "'." << '\n';
                    break;
            }
        }

        std::cout << prompt;
    }

    return 0;
}
