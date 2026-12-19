#pragma once

#include "engine/file_path.hpp"
#include "engine/md5.hpp"

#include <array>
#include <cstdint>

namespace engine {
struct File;

struct FootStepSoundFile {
    FilePath path;
    std::uint64_t size = 0;
    std::array<std::uint8_t, 16> digest = {};

    void resolve(FilePath const* source);
    void measure();
    bool same_file_as(FootStepSoundFile const& other) const;
    void copy_identity(FootStepSoundFile const& source);

private:
    static bool file_md5(File* file, Md5Digest& digest);
    static bool compare_file_contents(File* first, File* second);
};
}
