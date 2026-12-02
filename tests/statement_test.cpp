#include "minidb/statement.hpp"

#include <gtest/gtest.h>
#include <string>

TEST(PrepareStatement, SelectSucceeds) {
    minidb::PrepareResult result = minidb::prepare_statement("select");

    ASSERT_EQ(result.outcome, minidb::PrepareOutcome::Success);
    EXPECT_EQ(result.statement.type, minidb::StatementType::Select);
}

TEST(PrepareStatement, InsertSucceedsAndFillsRow) {
    minidb::PrepareResult result = 
        minidb::prepare_statement("insert 1 alice alice@example.com");

    ASSERT_EQ(result.outcome, minidb::PrepareOutcome::Success);

    EXPECT_EQ(result.statement.type, minidb::StatementType::Insert);
    EXPECT_EQ(result.statement.row.id, 1u);
    EXPECT_EQ(result.statement.row.username, "alice");
    EXPECT_EQ(result.statement.row.email, "alice@example.com");
}

TEST(PrepareStatement, EmptyLineIsUnrecognized) {
    minidb::PrepareResult result = minidb::prepare_statement("");

    ASSERT_EQ(result.outcome, minidb::PrepareOutcome::Unrecognized);
}

TEST(PrepareStatement, UnknownKeywordIsUnrecognized) {
    minidb::PrepareResult result = 
        minidb::prepare_statement("insertx 1 a b");

    ASSERT_EQ(result.outcome, minidb::PrepareOutcome::Unrecognized);
}

TEST(PrepareStatement, SelectWithExtraWordIsUnrecognized) {
    minidb::PrepareResult result = 
        minidb::prepare_statement("select x");

    ASSERT_EQ(result.outcome, minidb::PrepareOutcome::Unrecognized);
}

TEST(PrepareStatement, MissingValueIsSyntaxError) {
    minidb::PrepareResult result = 
        minidb::prepare_statement("insert 2 bob");

    ASSERT_EQ(result.outcome, minidb::PrepareOutcome::SyntaxError);
}

TEST(PrepareStatement, ExtraWordIsSyntaxError) {
    minidb::PrepareResult result = 
        minidb::prepare_statement("insert 1 a b c");

    ASSERT_EQ(result.outcome, minidb::PrepareOutcome::SyntaxError);
}

TEST(PrepareStatement, NonNumericIdIsSyntaxError) {
    minidb::PrepareResult result = 
        minidb::prepare_statement("insert abc a b");

    ASSERT_EQ(result.outcome, minidb::PrepareOutcome::SyntaxError);
}

TEST(PrepareStatement, SyntaxCheckComesBeforeValueCheck) {
    minidb::PrepareResult result = 
        minidb::prepare_statement("insert -1 a b c");

    ASSERT_EQ(result.outcome, minidb::PrepareOutcome::SyntaxError);
}

TEST(PrepareStatement, IdZeroIsNotPositive) {
    minidb::PrepareResult result = 
        minidb::prepare_statement("insert 0 a b");

    ASSERT_EQ(result.outcome, minidb::PrepareOutcome::IdNotPositive);
}

TEST(PrepareStatement, NegativeIdIsNotPositive) {
    minidb::PrepareResult result = 
        minidb::prepare_statement("insert -1 a b");

    ASSERT_EQ(result.outcome, minidb::PrepareOutcome::IdNotPositive);
}

TEST(PrepareStatement, MaxIdIsAccepted) {
    minidb::PrepareResult result = 
        minidb::prepare_statement("insert 4294967295 a b");

    ASSERT_EQ(result.outcome, minidb::PrepareOutcome::Success);

    EXPECT_EQ(result.statement.type, minidb::StatementType::Insert);
    EXPECT_EQ(result.statement.row.id, 4294967295u);
}

TEST(PrepareStatement, IdAboveMaxIsSyntaxError) {
    minidb::PrepareResult result = 
        minidb::prepare_statement("insert 4294967296 a b");

    ASSERT_EQ(result.outcome, minidb::PrepareOutcome::SyntaxError);
}

TEST(PrepareStatement, UsernameAtLimitIsAccepted) {
    minidb::PrepareResult result = 
        minidb::prepare_statement("insert 1 " + std::string(32, 'u') + " e");

    ASSERT_EQ(result.outcome, minidb::PrepareOutcome::Success);

    EXPECT_EQ(result.statement.type, minidb::StatementType::Insert);
    EXPECT_EQ(result.statement.row.id, 1u);
    EXPECT_EQ(result.statement.row.username, std::string(32, 'u'));
    EXPECT_EQ(result.statement.row.email, "e");
}

TEST(PrepareStatement, UsernameOverLimitIsTooLong) {
    minidb::PrepareResult result = 
        minidb::prepare_statement("insert 1 " + std::string(33, 'u') + " e");

    ASSERT_EQ(result.outcome, minidb::PrepareOutcome::StringTooLong);
}

TEST(PrepareStatement, EmailAtLimitIsAccepted) {
    minidb::PrepareResult result = 
        minidb::prepare_statement("insert 1 u " + std::string(255, 'e'));

    ASSERT_EQ(result.outcome, minidb::PrepareOutcome::Success);

    EXPECT_EQ(result.statement.type, minidb::StatementType::Insert);
    EXPECT_EQ(result.statement.row.id, 1u);
    EXPECT_EQ(result.statement.row.username, "u");
    EXPECT_EQ(result.statement.row.email, std::string(255, 'e'));
}

TEST(PrepareStatement, EmailOverLimitIsTooLong) {
    minidb::PrepareResult result = 
        minidb::prepare_statement("insert 1 u " + std::string(256, 'e'));

    ASSERT_EQ(result.outcome, minidb::PrepareOutcome::StringTooLong);
}