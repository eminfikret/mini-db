#ifndef MINIDB_FILE_HPP
#define MINIDB_FILE_HPP

#include <cstddef>
#include <span>
#include <string>

namespace minidb {
class File {
  public:
    explicit File(const std::string& file_name);
    void write_at(std::size_t offset, std::span<const std::byte> source);
    void read_at(std::size_t offset, std::span<std::byte> destination) const;
    [[nodiscard]] std::size_t size() const;
    void sync();
    void close();

  private:
    int fd_;
};
} // namespace minidb
#endif
