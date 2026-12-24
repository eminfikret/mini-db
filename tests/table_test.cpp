#include "minidb/table.hpp"

#include "minidb/statement.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <gtest/gtest.h>
#include <sstream>
#include <stdexcept>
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

[[nodiscard]] std::string fresh_db_path(const std::string& file_name) {
    std::filesystem::remove(file_name);
    return file_name;
}
} // namespace

TEST(ExecuteStatement, SelectOnEmptyTablePrintsNothing) {
    minidb::Table table{fresh_db_path("select_on_empty_table.db"), minidb::max_pages};
    const minidb::Statement statement{
        .type = minidb::StatementType::Select,
    };
    std::ostringstream oss;

    ASSERT_EQ(minidb::execute_statement(table, statement, oss), minidb::ExecuteOutcome::Success);
    ASSERT_EQ(oss.str(), "");
}

TEST(ExecuteStatement, InsertPrintsNothing) {
    minidb::Table table{fresh_db_path("insert_prints_nothing.db"), minidb::max_pages};
    const minidb::Statement statement{
        .type = minidb::StatementType::Insert,
        .row = {.id = 1, .username = "alice", .email = "alice@x.com"},
    };
    std::ostringstream oss;

    ASSERT_EQ(minidb::execute_statement(table, statement, oss), minidb::ExecuteOutcome::Success);
    ASSERT_EQ(oss.str(), "");
}

TEST(ExecuteStatement, SelectPrintsRowsInInsertOrder) {
    minidb::Table table{fresh_db_path("select_prints_in_order.db"), minidb::max_pages};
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
    minidb::Table table{fresh_db_path("1000_inserts_selected.db"), minidb::max_pages};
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
    minidb::Table table{fresh_db_path("rows_cross_boundary.db"), minidb::max_pages};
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
    minidb::Table table{fresh_db_path("inserts_into_full_table.db"), 1};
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

TEST(Table, RowsSurviveCloseAndReopen) {
    const std::string db_file{"rows_survive_reopen.db"};

    minidb::Table table_1{fresh_db_path(db_file), minidb::max_pages};
    std::ostringstream oss;

    for (std::uint32_t i = 1; i <= minidb::rows_per_page + 1; i++) {
        const minidb::Row row{.id = i,
                              .username = "user" + std::to_string(i),
                              .email = "user" + std::to_string(i) + "@x.com"};
        ASSERT_EQ(table_1.insert(row), minidb::ExecuteOutcome::Success);
    }

    table_1.close();

    minidb::Table table_2{db_file, minidb::max_pages};

    const minidb::Statement select_statement{
        .type = minidb::StatementType::Select,
    };
    ASSERT_EQ(minidb::execute_statement(table_2, select_statement, oss),
              minidb::ExecuteOutcome::Success);

    std::vector<std::string> printed_rows = split_lines(oss.str());

    EXPECT_EQ(table_2.num_rows(), 14u);
    ASSERT_EQ(printed_rows.size(), 14u);
    EXPECT_EQ(printed_rows.front(), "(1, user1, user1@x.com)");
    EXPECT_EQ(printed_rows.back(), "(14, user14, user14@x.com)");
}

TEST(Table, PartialRowMeansDamagedFile) {
    const std::string db_file{"partial_damaged_file.db"};

    minidb::File file{fresh_db_path(db_file)};
    const std::array<std::byte, 100> bytes{};
    file.write_at(0, bytes);
    file.close();

    EXPECT_THROW((minidb::Table{db_file, minidb::max_pages}), std::runtime_error);
}

TEST(Table, WholeLastPageMeansDamagedFile) {
    const std::string db_file{"whole_page_damaged_file.db"};

    minidb::File file{fresh_db_path(db_file)};
    const std::array<std::byte, 1> bytes{};
    file.write_at(minidb::page_size - 1, bytes);
    file.close();

    EXPECT_THROW((minidb::Table{db_file, minidb::max_pages}), std::runtime_error);
}

TEST(Table, MoreRowsThanCapacityMeansDamagedFile) {
    const std::string db_file{"rows_exceed_capacity.db"};

    minidb::Table table_1{fresh_db_path(db_file), minidb::max_pages};
    for (std::uint32_t i = 1; i <= minidb::rows_per_page + 1; i++) {
        const minidb::Row row{.id = i,
                              .username = "user" + std::to_string(i),
                              .email = "user" + std::to_string(i) + "@x.com"};
        ASSERT_EQ(table_1.insert(row), minidb::ExecuteOutcome::Success);
    }
    table_1.close();

    EXPECT_THROW((minidb::Table{db_file, 1}), std::runtime_error);
}
