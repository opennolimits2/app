#include "nolimits/no_limits2_coaster_extra_data_chunk.hpp"

#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2CoasterExtraDataChunk::identifier() const {
    return chunk_identifier("COAX");
}

void NoLimits2CoasterExtraDataChunk::write(File* file) const {
    ChunkedFile::write_color(file, nylon_color);
    ChunkedFile::write_color(file, floor_color);
    ChunkedFile::write_float(file, four_dimensional_center);
    ChunkedFile::write_float(file, default_four_dimensional_parameter);
    ChunkedFile::write_bool(file, has_second_accent_color);
    ChunkedFile::write_color(file, second_accent_color);
    ChunkedFile::write_bool(file, has_second_wheel_color);
    ChunkedFile::write_color(file, second_wheel_color);
    ChunkedFile::write_bool(file, mute_trains_roll);
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(harness_sound));
    ChunkedFile::write_padding(file, 0x28);
}

void NoLimits2CoasterExtraDataChunk::read(File* file) {
    nylon_color = ChunkedFile::read_color(file);
    floor_color = ChunkedFile::read_color(file);
    four_dimensional_center = ChunkedFile::read_float(file);
    default_four_dimensional_parameter = ChunkedFile::read_float(file);
    has_second_accent_color = ChunkedFile::read_bool(file);
    second_accent_color = ChunkedFile::read_color(file);
    has_second_wheel_color = ChunkedFile::read_bool(file);
    second_wheel_color = ChunkedFile::read_color(file);
    mute_trains_roll = ChunkedFile::read_bool(file);
    auto const stored_harness_sound = ChunkedFile::read_uint8(file);
    harness_sound = stored_harness_sound <= static_cast<std::uint8_t>(HarnessSound::none) ? static_cast<HarnessSound>(stored_harness_sound) : HarnessSound::style;
    ChunkedFile::skip(file, 0x28);
}
}
