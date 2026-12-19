#pragma once

#include "engine/file.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace engine {
struct BufferedTextReader {
    IntrusivePointer<File> file;
    std::uint64_t buffer_position = 0;
    std::uint64_t buffer_length = 0;
    std::unique_ptr<char[]> buffer;
    std::int64_t consumed = 0;
    std::uint64_t chunk_offset = 0;
    std::int64_t file_size = 0;
    bool opened = false;
    bool at_end = false;

    explicit BufferedTextReader(File* source);

    bool open();
    void close();
    std::int32_t read_character();
    void unread_character();
    void read_line(std::string& line);
};
}
