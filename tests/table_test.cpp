#include "minidb/table.hpp"

#include "minidb/statement.hpp"

#include <cstdint>
#include <gtest/gtest.h>
#include <sstream>
#include <string>
#include <vector>

TEST(ExecuteStatement, SelectOnEmptyTablePrintsNothing) {
    minidb::Table table{};
    minidb::Statement statement{
        .type = minidb::StatementType::Select,
    };
    std::ostringstream text;

    minidb::execute_statement(table, statement, text);

    ASSERT_EQ(text.str(), "");
}

TEST(ExecuteStatement, InsertPrintsNothing) {
    minidb::Table table{};
    minidb::Statement statement{
        .type = minidb::StatementType::Insert,
        .row = {
            .id = 1,
            .username = "alice",
            .email = "alice@x.com"
        },
    };
    std::ostringstream text;

    minidb::execute_statement(table, statement, text);

    ASSERT_EQ(text.str(), "");
}

TEST(ExecuteStatement, SelectPrintsRowsInInsertOrder) {
    minidb::Table table{};
    minidb::Statement insert_alice_statement{
        .type = minidb::StatementType::Insert,
        .row = {
            .id = 1,
            .username = "alice",
            .email = "alice@x.com"
        },
    };
    minidb::Statement insert_bob_statement{
        .type = minidb::StatementType::Insert,
        .row = {
            .id = 2,
            .username = "bob",
            .email = "bob@x.com"
        },
    };
    std::ostringstream text;

    minidb::execute_statement(table, insert_alice_statement, text);
    minidb::execute_statement(table, insert_bob_statement, text);

    minidb::Statement select_statement{
        .type = minidb::StatementType::Select,
    };
    minidb::execute_statement(table, select_statement, text);

    ASSERT_EQ(
        text.str(), 
        "(1, alice, alice@x.com)\n(2, bob, bob@x.com)\n"
    );
}

TEST(ExecuteStatement, ThousandInsertsAreAllSelected) {
    minidb::Table table{};
    std::ostringstream text;
    for (std::uint32_t i = 1; i <= 1000; i++) {
        minidb::Statement insert_statement{
            .type = minidb::StatementType::Insert,
            .row = {
                .id = i,
                .username = "user" + std::to_string(i),
                .email = "user" + std::to_string(i) + "@x.com"
            },
        };

        minidb::execute_statement(table, insert_statement, text);
    }

    minidb::Statement select_statement{
        .type = minidb::StatementType::Select,
    };
    minidb::execute_statement(table, select_statement, text);

    std::string printed_row;
    std::istringstream ss(text.str());
    std::vector<std::string> printed_rows;

    while (std::getline(ss, printed_row)) {
        printed_rows.push_back(printed_row);
    }
    
    ASSERT_EQ(printed_rows.size(), 1000u);
    EXPECT_EQ(printed_rows[0], "(1, user1, user1@x.com)");
    EXPECT_EQ(printed_rows[999], "(1000, user1000, user1000@x.com)");
}