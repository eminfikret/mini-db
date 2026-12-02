#include "minidb/meta_command.hpp"

#include <string>

namespace minidb {
MetaCommandResult do_meta_command(const std::string& line) {
    if (line == ".exit") {
        return MetaCommandResult::Exit;
    }

    return MetaCommandResult::Unrecognized;
}
} // namespace minidb