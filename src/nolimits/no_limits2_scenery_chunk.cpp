#include "nolimits/no_limits2_scenery_chunk.hpp"

#include "nolimits/no_limits2_additional1_scenery_info_chunk.hpp"
#include "nolimits/no_limits2_additional2_scenery_info_chunk.hpp"
#include "nolimits/no_limits2_scenery_instance_script_param_chunk.hpp"
#include "nolimits/no_limits2_user_texture_scenery_info_chunk.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;

constexpr std::uint8_t largest_placement_mode = 2;

constexpr std::uint8_t keep_uniform_scale_bit = 1u << 4;
}

std::uint32_t NoLimits2SceneryChunk::identifier() const {
    return chunk_identifier("SCEN");
}

void NoLimits2SceneryChunk::write(File* file) const {
    ChunkedFile::write_padding(file, 0x40);
    auto const object_count = checked_count(objects.size(), INT32_MAX);
    ChunkedFile::write_uint32(file, object_count);
    for (std::size_t index = 0; index < objects.size(); ++index) {
        auto const& object = objects[index];
        ChunkedFile::write_path(file, &object.path);
        ChunkedFile::write_bool(file, object.expanded);
        ChunkedFile::write_padding(file, 0x7f);
    }
    ChunkedFile::write_padding(file, 0x40);
    auto const instance_count = checked_count(instances.size(), INT32_MAX);
    ChunkedFile::write_uint32(file, instance_count);
    for (std::size_t index = 0; index < instances.size(); ++index) {
        auto const& instance = instances[index];
        ChunkedFile::write_uint32(file, instance.object_index);
        ChunkedFile::write_vector3(file, instance.position);
        ChunkedFile::write_vector3(file, instance.rotation);
        ChunkedFile::write_vector3(file, instance.scale);
        ChunkedFile::write_unicode_string(file, instance.name);
        ChunkedFile::write_bool(file, instance.dims_tunnel);
        ChunkedFile::write_bool(file, instance.locked);
        for (std::size_t color = 0; color < 4; ++color) {
            ChunkedFile::write_bool(file, instance.colors_enabled[color]);
            ChunkedFile::write_color(file, instance.colors[color]);
        }
        auto bits = static_cast<std::uint8_t>(instance.colors_enabled[4]);
        for (std::size_t color = 5; color < 8; ++color) {
            if (instance.colors_enabled[color]) {
                bits |= static_cast<std::uint8_t>(1u << (color - 4));
            }
        }
        if (instance.keep_uniform_scale) {
            bits |= keep_uniform_scale_bit;
        }
        ChunkedFile::write_uint8(file, bits);
        for (std::size_t color = 4; color < 8; ++color) {
            ChunkedFile::write_color(file, instance.colors[color]);
        }
        ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(instance.placement_mode));
    }
    ChunkedFile::write_padding(file, 0x40);
}

void NoLimits2SceneryChunk::read(File* file) {
    ChunkedFile::skip(file, 0x40);
    auto const object_count = ChunkedFile::read_uint32(file);
    objects.reserve(object_count);
    for (auto remaining = object_count; remaining != 0; --remaining) {
        auto& object = objects.emplace_back();
        ChunkedFile::read_path(file, &object.path);
        object.expanded = ChunkedFile::read_bool(file);
        ChunkedFile::skip(file, 0x7f);
    }
    ChunkedFile::skip(file, 0x40);
    auto const instance_count = ChunkedFile::read_uint32(file);
    instances.reserve(instance_count);
    for (auto remaining = instance_count; remaining != 0; --remaining) {
        auto& instance = instances.emplace_back();
        instance.object_index = ChunkedFile::read_uint32(file);
        instance.position = ChunkedFile::read_vector3(file);
        instance.rotation = ChunkedFile::read_vector3(file);
        instance.scale = ChunkedFile::read_vector3(file);
        ChunkedFile::read_unicode_string(file, instance.name);
        instance.dims_tunnel = ChunkedFile::read_bool(file);
        instance.locked = ChunkedFile::read_bool(file);
        for (std::size_t color = 0; color < 4; ++color) {
            instance.colors_enabled[color] = ChunkedFile::read_bool(file);
            instance.colors[color] = ChunkedFile::read_color(file);
        }
        auto const bits = ChunkedFile::read_uint8(file);
        for (std::size_t color = 4; color < 8; ++color) {
            instance.colors_enabled[color] = ((bits >> (color - 4)) & 1) != 0;
            instance.colors[color] = ChunkedFile::read_color(file);
        }
        instance.keep_uniform_scale = (bits & keep_uniform_scale_bit) != 0;
        instance.placement_mode = static_cast<InstancePlacementMode>(clamped_choice(ChunkedFile::read_uint8(file), largest_placement_mode));
    }
    ChunkedFile::skip(file, 0x40);
}

ChunkedFileChunk* NoLimits2SceneryChunk::create_sub_chunk(File*, std::uint32_t sub_identifier, std::uint32_t, ChunkedFileChunkOwner*) {
    switch (sub_identifier) {
    case chunk_identifier("SCAJ"):
        return append_new_chunk<NoLimits2Additional2SceneryInfoChunk>(additional2_instance_info_chunks);
    case chunk_identifier("SCAI"):
        return append_new_chunk<NoLimits2Additional1SceneryInfoChunk>(additional1_instance_info_chunks,
                                                                         [](NoLimits2Additional1SceneryInfoChunk& created) {
                                                                             created.instance_index = UINT32_MAX;
                                                                         });
    case chunk_identifier("SCUT"):
        return append_new_chunk<NoLimits2UserTextureSceneryInfoChunk>(user_texture_instance_info_chunks,
                                                                         [](NoLimits2UserTextureSceneryInfoChunk& created) {
                                                                             created.instance_index = UINT32_MAX;
                                                                             created.texture_slot = UINT32_MAX;
                                                                         });
    case chunk_identifier("SCSP"):
        return append_new_chunk<NoLimits2SceneryInstanceScriptParamChunk>(script_parameter_chunks);
    default:
        return nullptr;
    }
}

ChunkedFileChunk* NoLimits2SceneryChunk::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner*) const {
    if (auto* const found = chunk_at(script_parameter_chunks, index)) {
        return found;
    }
    if (auto* const found = chunk_at(additional1_instance_info_chunks, index)) {
        return found;
    }
    if (auto* const found = chunk_at(additional2_instance_info_chunks, index)) {
        return found;
    }
    auto const count = checked_count(user_texture_instance_info_chunks.size(), MAXIMUM_TABLE_ENTRY_COUNT);
    if (index < count) {
        return user_texture_instance_info_chunks[index].get();
    }
    return nullptr;
}
}
