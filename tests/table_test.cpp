#include "minidb/table.hpp"

#include "minidb/statement.hpp"

#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <sstream>
#include <string>
#include <vector>

namespace {
[[nodiscard]] std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> printed_rows;
    std::string printed_row;
    std::istringstream iss(text);

    while (std::getline(iss, printed_row)) {
        printed_rows.push_back(printed_row);
    }

    return printed_rows;
}
} // namespace

TEST(ExecuteStatement, SelectOnEmptyTablePrintsNothing) {
    minidb::Table table{minidb::max_pages};
    const minidb::Statement statement{
        .type = minidb::StatementType::Select,
    };
    std::ostringstream oss;

    ASSERT_EQ(minidb::execute_statement(table, statement, oss), minidb::ExecuteOutcome::Success);
    ASSERT_EQ(oss.str(), "");
}

TEST(ExecuteStatement, InsertPrintsNothing) {
    minidb::Table table{minidb::max_pages};
    const minidb::Statement statement{
        .type = minidb::StatementType::Insert,
        .row = {.id = 1, .username = "alice", .email = "alice@x.com"},
    };
    std::ostringstream oss;

    ASSERT_EQ(minidb::execute_statement(table, statement, oss), minidb::ExecuteOutcome::Success);
    ASSERT_EQ(oss.str(), "");
}

TEST(ExecuteStatement, SelectPrintsRowsInInsertOrder) {
    minidb::Table table{minidb::max_pages};
    const minidb::Statement insert_alice_statement{
        .type = minidb::StatementType::Insert,
        .row = {.id = 1, .username = "alice", .email = "alice@x.com"},
    };
    const minidb::Statement insert_bob_statement{
        .type = minidb::StatementType::Insert,
        .row = {.id = 2, .username = "bob", .email = "bob@x.com"},
    };
    std::ostringstream oss;

    ASSERT_EQ(minidb::execute_statement(table, insert_alice_statement, oss),
              minidb::ExecuteOutcome::Success);
    ASSERT_EQ(minidb::execute_statement(table, insert_bob_statement, oss),
              minidb::ExecuteOutcome::Success);

    const minidb::Statement select_statement{
        .type = minidb::StatementType::Select,
    };

    ASSERT_EQ(minidb::execute_statement(table, select_statement, oss),
              minidb::ExecuteOutcome::Success);

    ASSERT_EQ(oss.str(), "(1, alice, alice@x.com)\n(2, bob, bob@x.com)\n");
}

TEST(ExecuteStatement, ThousandInsertsAreAllSelected) {
    minidb::Table table{minidb::max_pages};
    std::ostringstream oss;
    for (std::uint32_t i = 1; i <= 1000; i++) {
        minidb::Statement insert_statement{
            .type = minidb::StatementType::Insert,
            .row = {.id = i,
                    .username = "user" + std::to_string(i),
                    .email = "user" + std::to_string(i) + "@x.com"},
        };

        ASSERT_EQ(minidb::execute_statement(table, insert_statement, oss),
                  minidb::ExecuteOutcome::Success);
    }

    const minidb::Statement select_statement{
        .type = minidb::StatementType::Select,
    };
    ASSERT_EQ(minidb::execute_statement(table, select_statement, oss),
              minidb::ExecuteOutcome::Success);

    std::vector<std::string> printed_rows = split_lines(oss.str());

    ASSERT_EQ(printed_rows.size(), 1000u);
    EXPECT_EQ(printed_rows[0], "(1, user1, user1@x.com)");
    EXPECT_EQ(printed_rows[999], "(1000, user1000, user1000@x.com)");
}

TEST(ExecuteStatement, RowsCrossThePageBoundary) {
    minidb::Table table{minidb::max_pages};
    std::ostringstream oss;

    const minidb::Statement insert_statement_1{
        .type = minidb::StatementType::Insert,
        .row = {.id = 1, .username = "a", .email = "a@x.com"},
    };

    const minidb::Statement insert_statement_2{
        .type = minidb::StatementType::Insert,
        .row = {.id = 2, .username = "b", .email = "b@x.com"},
    };

    for (std::size_t i = 0; i < minidb::rows_per_page; i++) {
        ASSERT_EQ(minidb::execute_statement(table, insert_statement_1, oss),
                  minidb::ExecuteOutcome::Success);
    }
    ASSERT_EQ(minidb::execute_statement(table, insert_statement_2, oss),
              minidb::ExecuteOutcome::Success);

    const minidb::Statement select_statement{
        .type = minidb::StatementType::Select,
    };
    ASSERT_EQ(minidb::execute_statement(table, select_statement, oss),
              minidb::ExecuteOutcome::Success);

    std::vector<std::string> printed_rows = split_lines(oss.str());

    EXPECT_EQ(table.num_rows(), minidb::rows_per_page + 1);
    ASSERT_EQ(printed_rows.size(), minidb::rows_per_page + 1);
    EXPECT_EQ(printed_rows.front(), "(1, a, a@x.com)");
    EXPECT_EQ(printed_rows.back(), "(2, b, b@x.com)");
}

TEST(ExecuteStatement, InsertIntoFullTableFails) {
    minidb::Table table{1};
    std::ostringstream oss;

    const minidb::Statement insert_statement_1{
        .type = minidb::StatementType::Insert,
        .row = {.id = 1, .username = "a", .email = "a@x.com"},
    };

    const minidb::Statement insert_statement_2{
        .type = minidb::StatementType::Insert,
        .row = {.id = 2, .username = "b", .email = "b@x.com"},
    };

    for (std::size_t i = 0; i < minidb::rows_per_page; i++) {
        ASSERT_EQ(minidb::execute_statement(table, insert_statement_1, oss),
                  minidb::ExecuteOutcome::Success);
    }
    EXPECT_EQ(minidb::execute_statement(table, insert_statement_2, oss),
              minidb::ExecuteOutcome::TableFull);

    const minidb::Statement select_statement{
        .type = minidb::StatementType::Select,
    };
    ASSERT_EQ(minidb::execute_statement(table, select_statement, oss),
              minidb::ExecuteOutcome::Success);

    std::vector<std::string> printed_rows = split_lines(oss.str());

    EXPECT_EQ(table.num_rows(), minidb::rows_per_page);
    ASSERT_EQ(printed_rows.size(), minidb::rows_per_page);
    EXPECT_EQ(printed_rows.back(), "(1, a, a@x.com)");
}
