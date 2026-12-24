#include "minidb/file.hpp"

#include <cerrno>
#include <fcntl.h>
#include <stdexcept>
#include <sys/stat.h>
#include <system_error>
#include <unistd.h>

namespace minidb {
namespace {
[[noreturn]] void throw_system_error(int error, const std::string& message) {
    throw std::system_error{error, std::generic_category(), message};
}
} // namespace
File::File(const std::string& file_name) : fd_{::open(file_name.c_str(), O_RDWR | O_CREAT, 0644)} {
    if (fd_ == -1) {
        const int error = errno;
        throw_system_error(error, "cannot open '" + file_name + "'");
    }
}

void File::write_at(std::size_t offset, std::span<const std::byte> source) {
    const ssize_t pwrite_result =
        ::pwrite(fd_, source.data(), source.size(), static_cast<off_t>(offset));

    if (pwrite_result == -1) {
        const int error = errno;
        throw_system_error(error, "cannot write to file");
    }

    if (static_cast<std::size_t>(pwrite_result) != source.size()) {
        throw std::runtime_error{"wrote fewer bytes than asked"};
    }
}

void File::read_at(std::size_t offset, std::span<std::byte> destination) const {
    const ssize_t pread_result =
        ::pread(fd_, destination.data(), destination.size(), static_cast<off_t>(offset));

    if (pread_result == -1) {
        const int error = errno;
        throw_system_error(error, "cannot read from file");
    }

    if (static_cast<std::size_t>(pread_result) != destination.size()) {
        throw std::runtime_error{"read fewer bytes than asked"};
    }
}

std::size_t File::size() const {
    struct stat info{};
    const int fstat_result = ::fstat(fd_, &info);

    if (fstat_result == -1) {
        const int error = errno;
        throw_system_error(error, "cannot get file size");
    }

    return static_cast<std::size_t>(info.st_size);
}

void File::sync() {
    const int sync_result = ::fsync(fd_);

    if (sync_result == -1) {
        const int error = errno;
        throw_system_error(error, "cannot sync file");
    }
}

void File::close() {
    const int close_result = ::close(fd_);
    fd_ = -1;

    if (close_result == -1) {
        const int error = errno;
        throw_system_error(error, "cannot close file");
    }
}
} // namespace minidb