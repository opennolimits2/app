#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
struct LibraryVersions {
    std::string jpeg_version;
    std::string zlib_version_text;
    std::string vorbis_version;
    std::string theora_version;
    std::string bison_version;
    std::string flex_version;
    std::string oculus_version;
    std::string open_vr_version;
    std::uint32_t zlib_compile_flags = 0;

    void collect();

private:
    static void assign_version(std::string& version, char const* text);
};
}
