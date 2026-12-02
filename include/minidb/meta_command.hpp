#ifndef MINIDB_META_COMMAND_HPP
#define MINIDB_META_COMMAND_HPP

#include <string>

namespace minidb {
enum class MetaCommandResult {
    Exit,
    Unrecognized
};

[[nodiscard]] MetaCommandResult do_meta_command(const std::string& line);
} // namespace minidb

#endif