#include "nolimits/no_limits2_script_chunk.hpp"

#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2ScriptChunk::identifier() const {
    return chunk_identifier("SCRT");
}

void NoLimits2ScriptChunk::read(File* file) {
    std::string parameter_name;
    FilePath parameter_path;
    ChunkedFile::read_unicode_string(file, script.description);
    ChunkedFile::read_path(file, &script.preview_path);
    ChunkedFile::read_path(file, &script.class_path);
    ChunkedFile::read_unicode_string(file, script.class_name);
    auto const count = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    for (std::int32_t index = 0; index < count; ++index) {
        ChunkedFile::read_unicode_string(file, parameter_name);
        ChunkedFile::read_path(file, &parameter_path);
        script.resources.try_emplace(parameter_name, parameter_path);
    }
    script.shared_vm = ChunkedFile::read_bool(file);
    ChunkedFile::skip(file, 7);
}

void NoLimits2ScriptChunk::initialize_script() {
    script.shared_vm = true;
}
}
