#include "nolimits/library_versions.hpp"

#include <cstdint>
#include <string>
#include <theora/theoradec.h>
#include <vorbis/codec.h>
#include <zlib.h>

#include <array>
#include <cstdio>
#include <memory>
#include <new>

namespace nolimits {

namespace {

constexpr std::int32_t JPEG_LIBRARY_VERSION_MAJOR = 9;
constexpr std::int32_t JPEG_LIBRARY_VERSION_MINOR = 5;

}

void LibraryVersions::assign_version(std::string& version, char const* text) {
    if (text == nullptr) {
        version.clear();
        return;
    }
    version.assign(text);
}

void LibraryVersions::collect() {
    std::array<char, 0x100> jpeg_text;
    std::snprintf(jpeg_text.data(), jpeg_text.size(), "%d.%d", JPEG_LIBRARY_VERSION_MAJOR, JPEG_LIBRARY_VERSION_MINOR);
    jpeg_version.assign(jpeg_text.data());
    assign_version(zlib_version_text, zlibVersion());
    zlib_compile_flags = static_cast<std::uint32_t>(zlibCompileFlags());
    assign_version(vorbis_version, vorbis_version_string());
    assign_version(theora_version, th_version_string());
    bison_version.assign("3.8.2");
    flex_version.assign("2.6.4");
    oculus_version.clear();
    open_vr_version.clear();
}

}
