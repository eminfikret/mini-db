#include "minidb/meta_command.hpp"
#include "minidb/statement.hpp"
#include "minidb/table.hpp"

#include <cstddef>
#include <exception>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>

namespace {
void run_statement(minidb::Table& table, const minidb::Statement& statement) {
    minidb::ExecuteOutcome execute_outcome = minidb::execute_statement(table, statement, std::cout);
    switch (execute_outcome) {
        case minidb::ExecuteOutcome::Success:
            std::cout << "Executed." << '\n';
            break;
        case minidb::ExecuteOutcome::TableFull:
            std::cout << "Error: Table full." << '\n';
            break;
    }
}

void run_session(const std::string& file_path) {
    minidb::Table table{file_path, minidb::max_pages};

    const std::string prompt = "db > ";
    std::cout << prompt;

    std::string line{};
    while (std::getline(std::cin, line)) {
        if (line.starts_with('.')) {
            minidb::MetaCommandResult result = minidb::do_meta_command(line);

            switch (result) {
                case minidb::MetaCommandResult::Exit:
                    table.close();
                    return;
                case minidb::MetaCommandResult::Unrecognized:
                    std::cout << "Unrecognized command '" << line << "'." << '\n';
                    break;
            }
        } else {
            minidb::PrepareResult result = minidb::prepare_statement(line);

            switch (result.outcome) {
                case minidb::PrepareOutcome::Success:
                    run_statement(table, result.statement);
                    break;
                case minidb::PrepareOutcome::IdNotPositive:
                    std::cout << "ID must be positive." << '\n';
                    break;
                case minidb::PrepareOutcome::StringTooLong:
                    std::cout << "String is too long." << '\n';
                    break;
                case minidb::PrepareOutcome::SyntaxError:
                    std::cout << "Syntax error. Could not parse statement." << '\n';
                    break;
                case minidb::PrepareOutcome::Unrecognized:
                    std::cout << "Unrecognized keyword at start of '" << line << "'." << '\n';
                    break;
            }
        }

        std::cout << prompt;
    }
}
} // namespace

int main(int argc, char* argv[]) {
    const std::span<char*> words{argv, static_cast<std::size_t>(argc)};

    if (words.size() != 2) {
        std::cerr << "Usage: mini-db <database file>" << '\n';
        return 1;
    }

    const std::string file_path{words[1]};

    try {
        run_session(file_path);
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
