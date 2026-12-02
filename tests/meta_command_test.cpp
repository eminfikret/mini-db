#include "minidb/meta_command.hpp"

#include <gtest/gtest.h>

TEST(MetaCommand, ExitIsRecognized) {
    minidb::MetaCommandResult result = 
        minidb::do_meta_command(".exit");

    ASSERT_EQ(result, minidb::MetaCommandResult::Exit);
}

TEST(MetaCommand, UnknownCommandIsUnrecognized) {
    minidb::MetaCommandResult result = 
        minidb::do_meta_command(".foo");

    ASSERT_EQ(result, minidb::MetaCommandResult::Unrecognized);
}