#include "nolimits/no_limits2_track_trigger_point_chunk.hpp"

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

std::uint32_t NoLimits2TrackTriggerPointChunk::identifier() const {
    return chunk_identifier("TTRG");
}

void NoLimits2TrackTriggerPointChunk::write(File* file) const {
    ChunkedFile::write_double(file, position);
    ChunkedFile::write_unicode_string(file, name);
    ChunkedFile::write_uint32(file, trigger_type);
    ChunkedFile::write_padding(file, 0x1a);
}

void NoLimits2TrackTriggerPointChunk::read(File* file) {
    position = ChunkedFile::read_double(file);
    ChunkedFile::read_unicode_string(file, name);
    trigger_type = ChunkedFile::read_uint32(file);
    ChunkedFile::skip(file, 0x1a);
}
}
