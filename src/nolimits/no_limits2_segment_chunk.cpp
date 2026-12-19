#include "nolimits/no_limits2_segment_chunk.hpp"

#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2SegmentChunk::identifier() const {
    return chunk_identifier("SEGM");
}

void NoLimits2SegmentChunk::write(File* file) const {
    ChunkedFile::write_bool(file, settings.overrides_main_color);
    ChunkedFile::write_color(file, {.channels = settings.rail_color});
    ChunkedFile::write_color(file, {.channels = settings.tie_color});
    ChunkedFile::write_color(file, {.channels = settings.main_color});
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(settings.tunnel));
    ChunkedFile::write_bool(file, settings.left_catwalk);
    ChunkedFile::write_bool(file, settings.right_catwalk);
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(settings.style_slot));
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(settings.spine_color_scheme));
    ChunkedFile::write_bool(file, settings.hidden);
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(settings.wooden_support_flags));
    ChunkedFile::write_color(file, {.channels = settings.handrails_color});
    ChunkedFile::write_color(file, {.channels = settings.catwalk_color});
    ChunkedFile::write_bool(file, settings.transparent_catwalks);
    ChunkedFile::write_bool(file, settings.overrides_rail_color);
    ChunkedFile::write_bool(file, settings.overrides_tie_color);
    ChunkedFile::write_bool(file, settings.overrides_handrails_color);
    ChunkedFile::write_bool(file, settings.overrides_catwalk_color);
    ChunkedFile::write_bool(file, settings.overrides_spine_color_scheme);
    ChunkedFile::write_bool(file, settings.left_rail_lights);
    ChunkedFile::write_color(file, {.channels = settings.rail_lights_colors[0]});
    ChunkedFile::write_bool(file, settings.right_rail_lights);
    ChunkedFile::write_color(file, {.channels = settings.rail_lights_colors[1]});
    ChunkedFile::write_uint8(file, settings.tie_spacing);
    ChunkedFile::write_padding(file, 0x2c);
}

void NoLimits2SegmentChunk::read(File* file) {
    settings.overrides_main_color = ChunkedFile::read_bool(file);
    settings.rail_color = ChunkedFile::read_color(file).channels;
    settings.tie_color = ChunkedFile::read_color(file).channels;
    settings.main_color = ChunkedFile::read_color(file).channels;
    settings.tunnel = static_cast<TunnelType>(clamped_choice<std::uint8_t>(ChunkedFile::read_uint8(file), 6));
    settings.left_catwalk = ChunkedFile::read_bool(file);
    settings.right_catwalk = ChunkedFile::read_bool(file);
    settings.style_slot = ChunkedFile::read_uint8(file);
    settings.spine_color_scheme = ChunkedFile::read_uint8(file);
    settings.hidden = ChunkedFile::read_bool(file);
    settings.wooden_support_flags = static_cast<WoodenSupportFlag>(ChunkedFile::read_uint32(file));
    settings.handrails_color = ChunkedFile::read_color(file).channels;
    settings.catwalk_color = ChunkedFile::read_color(file).channels;
    settings.transparent_catwalks = ChunkedFile::read_bool(file);
    settings.overrides_rail_color = ChunkedFile::read_bool(file);
    settings.overrides_tie_color = ChunkedFile::read_bool(file);
    settings.overrides_handrails_color = ChunkedFile::read_bool(file);
    settings.overrides_catwalk_color = ChunkedFile::read_bool(file);
    settings.overrides_spine_color_scheme = ChunkedFile::read_bool(file);
    settings.left_rail_lights = ChunkedFile::read_bool(file);
    settings.rail_lights_colors[0] = ChunkedFile::read_color(file).channels;
    settings.right_rail_lights = ChunkedFile::read_bool(file);
    settings.rail_lights_colors[1] = ChunkedFile::read_color(file).channels;
    settings.tie_spacing = clamped_choice<std::uint8_t>(ChunkedFile::read_uint8(file), 5);
    ChunkedFile::skip(file, 0x2c);
}
}
