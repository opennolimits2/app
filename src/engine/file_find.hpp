#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
enum class FileFindType : std::uint8_t {
    file = 0,
    directory = 1,
    volume = 2,
};

struct FileFind;

using FileFindReference = IntrusivePointer<FileFind>;

struct FileFind : RefObject {
    FileFind(FileFindType type, std::string const& name, std::string const& path, std::string const& link_name);
    ~FileFind() override;

    std::string path;
    std::string name;
    std::string link_name;
    FileFindReference next;
    FileFindType type = FileFindType::file;
    bool hidden = false;
    bool write_protected = false;

    void set_link_name(char const* text);
    void set_next(FileFind* following);
    FileFindReference get_next() const;
    FileFindReference sort_chain();
    std::string const& label() const;
};
}
