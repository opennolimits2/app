#include "nolimits/no_limits2_individual_car_setup_chunk.hpp"

#include "engine/string_w.hpp"
#include "engine/v_string_w.hpp"
#include "nolimits/individual_car_entry.hpp"
#include "nolimits/no_limits2_extended_individual_car_setup_chunk.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;

constexpr std::uint32_t ALL_PARTS_MASK = 0x1f;

constexpr std::uint32_t INDIVIDUAL_CAR_FLAG_COUNT = 8;
}

std::uint32_t NoLimits2IndividualCarSetupChunk::identifier() const {
    return chunk_identifier("INDC");
}

void NoLimits2IndividualCarSetupChunk::write(File* file) const {
    ChunkedFile::write_bool(file, (colors.enabled_colors & ALL_PARTS_MASK) == ALL_PARTS_MASK);
    for (auto const color : {colors.car, colors.seat, colors.harness, colors.bogie, colors.chassis, colors.accent, colors.wheel, colors.floor}) {
        ChunkedFile::write_color(file, color);
    }
    ChunkedFile::write_padding(file, 3);
    ChunkedFile::write_uint32(file, static_cast<std::uint8_t>(colors.enabled_colors));
    auto const count = checked_count(entries.size(), INT32_MAX);
    ChunkedFile::write_uint32(file, count);
    for (std::size_t index = 0; index < entries.size(); ++index) {
        auto const& entry = entries[index];
        ChunkedFile::write_uint32(file, entry.value);
        ChunkedFile::write_path(file, &entry.path);
        ChunkedFile::write_padding(file, 8);
    }
}

void NoLimits2IndividualCarSetupChunk::read(File* file) {
    engine::StringW text;
    colors.enabled_colors = 0;
    if (ChunkedFile::read_bool(file)) {
        colors.enabled_colors |= ALL_PARTS_MASK;
    }
    for (auto* const color : {&colors.car, &colors.seat, &colors.harness, &colors.bogie, &colors.chassis, &colors.accent, &colors.wheel, &colors.floor}) {
        *color = ChunkedFile::read_color(file);
    }
    ChunkedFile::skip(file, 3);
    auto const bits = ChunkedFile::read_uint32(file);
    for (std::uint32_t bit = 0; bit < INDIVIDUAL_CAR_FLAG_COUNT; ++bit) {
        auto const color_bit_mask = 1u << bit;
        if ((bits & color_bit_mask) != 0) {
            colors.enabled_colors |= color_bit_mask;
        }
    }
    auto const count = ChunkedFile::read_uint32(file);
    entries.resize(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        auto& entry = entries[index];
        entry.value = ChunkedFile::read_uint32(file);
        ChunkedFile::read_wide_text(file, &text);
        auto utf8 = text.utf8_text();
        entry.path.assign_moved_string(utf8);
        ChunkedFile::skip(file, 8);
    }
}

ChunkedFileChunk* NoLimits2IndividualCarSetupChunk::create_sub_chunk(File*, std::uint32_t sub_identifier, std::uint32_t, engine::ChunkedFileChunkOwner*) {
    if (sub_identifier != chunk_identifier("INDD")) {
        return nullptr;
    }
    return install_new_chunk<NoLimits2ExtendedIndividualCarSetupChunk>(extended);
}

ChunkedFileChunk* NoLimits2IndividualCarSetupChunk::sub_chunk(File*, std::uint32_t index, engine::ChunkedFileChunkOwner*) const {
    return index == 0 ? extended.get() : nullptr;
}

void NoLimits2IndividualCarSetupChunk::attach_extended() {
    if ((colors.enabled_colors & (StyleColors::SECOND_ACCENT | StyleColors::SECOND_WHEEL)) == 0) {
        return;
    }
    auto created = std::make_unique<NoLimits2ExtendedIndividualCarSetupChunk>();
    created->second_accent_color = colors.second_accent;
    created->second_wheel_color = colors.second_wheel;
    created->enabled_color_bits = colors.enabled_colors;
    extended = std::move(created);
}

void NoLimits2IndividualCarSetupChunk::apply_extended() {
    if (extended == nullptr) {
        return;
    }
    auto const& source = static_cast<NoLimits2ExtendedIndividualCarSetupChunk const&>(*extended);
    if ((source.enabled_color_bits & StyleColors::SECOND_ACCENT) != 0) {
        colors.second_accent = source.second_accent_color;
        colors.enabled_colors |= StyleColors::SECOND_ACCENT;
    }
    if ((source.enabled_color_bits & StyleColors::SECOND_WHEEL) != 0) {
        colors.second_wheel = source.second_wheel_color;
        colors.enabled_colors |= StyleColors::SECOND_WHEEL;
    }
}
}
