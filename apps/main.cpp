#include "minidb/meta_command.hpp"
#include "minidb/statement.hpp"
#include "minidb/table.hpp"

#include <iostream>
#include <string>

int main() {
    minidb::Table table{};

    const std::string prompt = "db > ";
    std::cout << prompt;

    std::string line{};
    while (std::getline(std::cin, line)) {
        if (line.starts_with('.')) {
            minidb::MetaCommandResult result =  minidb::do_meta_command(line);

            switch (result) {
                case minidb::MetaCommandResult::Exit:
                    return 0;
                case minidb::MetaCommandResult::Unrecognized:
                    std::cout << "Unrecognized command '" << line << "'." << '\n';
                    break;
            }
        } else {
            minidb::PrepareResult result = minidb::prepare_statement(line);

            switch (result.outcome) {
                case minidb::PrepareOutcome::Success:
                    minidb::execute_statement(table, result.statement, std::cout);
                    std::cout << "Executed." << '\n';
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

    return 0;
}
