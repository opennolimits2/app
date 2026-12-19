#include "nolimits/no_limits2_coaster_chunk.hpp"

#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;

constexpr std::uint8_t largest_wear_type = 2;

constexpr std::uint8_t largest_rail_type = 1;
}

std::uint32_t NoLimits2CoasterChunk::identifier() const {
    return chunk_identifier("COAS");
}

void NoLimits2CoasterChunk::write(File* file) const {
    ChunkedFile::write_unicode_string(file, name);
    ChunkedFile::write_color(file, {.channels = style_settings.wireframe_color});
    ChunkedFile::write_uint8(file, heartline_offset_source);
    ChunkedFile::write_double(file, custom_heartline_offset.x);
    ChunkedFile::write_double(file, custom_heartline_offset.y);
    ChunkedFile::write_unicode_string(file, style);
    ChunkedFile::write_uint32(file, style_id);
    ChunkedFile::write_color(file, {.channels = style_settings.rail_color});
    ChunkedFile::write_color(file, {.channels = style_settings.tie_color});
    ChunkedFile::write_color(file, {.channels = style_settings.main_color});
    ChunkedFile::write_color(file, {.channels = style_settings.car_color});
    ChunkedFile::write_color(file, {.channels = style_settings.seat_color});
    ChunkedFile::write_color(file, {.channels = style_settings.harness_color});
    ChunkedFile::write_color(file, {.channels = style_settings.gear_color});
    ChunkedFile::write_bool(file, frozen);
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(style_settings.spine_color_scheme));
    ChunkedFile::write_color(file, {.channels = style_settings.support_color});
    ChunkedFile::write_color(file, {.channels = style_settings.tunnel_color});
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(style_settings.wear_type));
    ChunkedFile::write_color(file, {.channels = style_settings.chassis_color});
    ChunkedFile::write_uint8(file, operating_mode);
    ChunkedFile::write_uint8(file, style_settings.rail_type);
    ChunkedFile::write_color(file, {.channels = style_settings.handrails_color});
    ChunkedFile::write_color(file, {.channels = style_settings.catwalk_color});
    ChunkedFile::write_uint8(file, friction_model_type);
    ChunkedFile::write_bool(file, hide_wireframe);
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(cars_per_train));
    ChunkedFile::write_uint8(file, reserved);
    ChunkedFile::write_padding(file, 1);
    ChunkedFile::write_bool(file, style_settings.no_paint);
    ChunkedFile::write_color(file, {.channels = style_settings.accent_color});
}

void NoLimits2CoasterChunk::read(File* file) {
    ChunkedFile::read_unicode_string(file, name);
    style_settings.wireframe_color = ChunkedFile::read_color(file).channels;
    heartline_offset_source = ChunkedFile::read_uint8(file);
    custom_heartline_offset.x = ChunkedFile::read_double(file);
    custom_heartline_offset.y = ChunkedFile::read_double(file);
    ChunkedFile::read_unicode_string(file, style);
    style_id = ChunkedFile::read_uint32(file);
    style_settings.rail_color = ChunkedFile::read_color(file).channels;
    style_settings.tie_color = ChunkedFile::read_color(file).channels;
    style_settings.main_color = ChunkedFile::read_color(file).channels;
    style_settings.car_color = ChunkedFile::read_color(file).channels;
    style_settings.seat_color = ChunkedFile::read_color(file).channels;
    style_settings.harness_color = ChunkedFile::read_color(file).channels;
    style_settings.gear_color = ChunkedFile::read_color(file).channels;
    frozen = ChunkedFile::read_bool(file);
    style_settings.spine_color_scheme = ChunkedFile::read_uint8(file);
    style_settings.support_color = ChunkedFile::read_color(file).channels;
    style_settings.tunnel_color = ChunkedFile::read_color(file).channels;
    style_settings.wear_type = static_cast<WearType>(clamped_choice(ChunkedFile::read_uint8(file), largest_wear_type));
    style_settings.chassis_color = ChunkedFile::read_color(file).channels;
    operating_mode = ChunkedFile::read_uint8(file);
    style_settings.rail_type = clamped_choice(ChunkedFile::read_uint8(file), largest_rail_type);
    style_settings.handrails_color = ChunkedFile::read_color(file).channels;
    style_settings.catwalk_color = ChunkedFile::read_color(file).channels;
    friction_model_type = ChunkedFile::read_uint8(file);
    hide_wireframe = ChunkedFile::read_bool(file);
    cars_per_train = ChunkedFile::read_uint8(file);
    reserved = ChunkedFile::read_uint8(file);
    ChunkedFile::skip(file, 1);
    style_settings.no_paint = ChunkedFile::read_bool(file);
    style_settings.accent_color = ChunkedFile::read_color(file).channels;
}

NoLimits2CoasterChunk::NoLimits2CoasterChunk() {
    frozen = false;
    hide_wireframe = false;
    reserved = 0;
    cars_per_train = 0;
    operating_mode = 0;
    friction_model_type = 0;
    heartline_offset_source = 0;
    style_settings.reset();
    custom_heartline_offset = {};
    style_id = 0;
}

ChunkedFileChunk* NoLimits2CoasterChunk::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner*) const {
    if (auto* const found = chunk_at(custom_tracks, index)) {
        return found;
    }
    if (auto* const found = chunk_at(special_tracks, index)) {
        return found;
    }
    if (auto* const found = chunk_at(trains, index)) {
        return found;
    }
    if (auto* const found = chunk_at(scripts, index)) {
        return found;
    }
    if (auto* const found = chunk_at(style_options, index)) {
        return found;
    }
    return indexed_sub_chunk({file_scripts.get(), supports.get(), custom_friction.get(), extra_data.get()}, index);
}
}
