#include "nolimits/no_limits2_path_chunk.hpp"

#include "engine/allege.hpp"
#include "engine/intern/memory_file.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2PathChunk::identifier() const {
    return chunk_identifier("PTH1");
}

void NoLimits2PathChunk::write(File* file) const {
    ASSERT(data != nullptr);
    ChunkedFile::write_padding(file, 2);
    ChunkedFile::write_float(file, data->width);
    for (auto const position : data->positions) {
        ChunkedFile::write_double(file, position);
    }
    ChunkedFile::write_bool(file, data->curved);
    ChunkedFile::write_double(file, data->heading);
    ChunkedFile::write_double(file, data->length);
    ChunkedFile::write_double(file, data->radius);
    ChunkedFile::write_double(file, data->sweep);
    ChunkedFile::write_double(file, data->arc_center.x);
    ChunkedFile::write_double(file, data->arc_center.y);
    ChunkedFile::write_double(file, data->arc_center.z);
    ChunkedFile::write_uint32(file, path_string_index);
    ChunkedFile::write_uint32(file, curb_string_index);
    ChunkedFile::write_bool(file, data->end_mode);
    ChunkedFile::write_padding(file, 0x37);
}

void NoLimits2PathChunk::read(File* file) {
    data = std::make_unique<PathData>();
    ChunkedFile::skip(file, 2);
    data->width = ChunkedFile::read_float(file);
    for (auto& position : data->positions) {
        position = ChunkedFile::read_double(file);
    }
    data->curved = ChunkedFile::read_bool(file);
    data->heading = ChunkedFile::read_double(file);
    data->length = ChunkedFile::read_double(file);
    data->radius = ChunkedFile::read_double(file);
    data->sweep = ChunkedFile::read_double(file);
    data->arc_center.x = ChunkedFile::read_double(file);
    data->arc_center.y = ChunkedFile::read_double(file);
    data->arc_center.z = ChunkedFile::read_double(file);
    path_string_index = ChunkedFile::read_uint32(file);
    curb_string_index = ChunkedFile::read_uint32(file);
    data->end_mode = ChunkedFile::read_bool(file);
    ChunkedFile::skip(file, 0x37);
}
}
