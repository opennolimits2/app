#include "nolimits/no_limits2_scenery_instance_script_param_chunk.hpp"

#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2SceneryInstanceScriptParamChunk::identifier() const {
    return chunk_identifier("SCSP");
}

void NoLimits2SceneryInstanceScriptParamChunk::write(File* file) const {
    ChunkedFile::write_uint32(file, type);
    ChunkedFile::write_unicode_string(file, name);
    ChunkedFile::write_padding(file, 8);
    ChunkedFile::write_bool(file, bool_value);
    ChunkedFile::write_uint32(file, integer_value);
    ChunkedFile::write_double(file, double_value);
    ChunkedFile::write_unicode_string(file, string_value);
    ChunkedFile::write_path(file, &path_value);
    ChunkedFile::write_padding(file, 0x10);
}

void NoLimits2SceneryInstanceScriptParamChunk::read(File* file) {
    type = ChunkedFile::read_uint32(file);
    ChunkedFile::read_unicode_string(file, name);
    ChunkedFile::skip(file, 8);
    bool_value = ChunkedFile::read_bool(file);
    integer_value = ChunkedFile::read_uint32(file);
    double_value = ChunkedFile::read_double(file);
    ChunkedFile::read_unicode_string(file, string_value);
    ChunkedFile::read_path(file, &path_value);
    ChunkedFile::skip(file, 0x10);
}
}
