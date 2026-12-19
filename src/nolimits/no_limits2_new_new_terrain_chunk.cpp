#include "nolimits/no_limits2_new_new_terrain_chunk.hpp"

#include "engine/allege.hpp"
#include "engine/compression.hpp"
#include "engine/intern/memory_file.hpp"
#include "engine/v_string_w.hpp"
#include "nolimits/no_limits2_terrain_chunk.hpp"
#include "nolimits/no_limits2_terrain_extra_layer_data.hpp"
#include "nolimits/no_limits2_terrain_user_layer_data.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/terrain_value_clusters.hpp"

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

constexpr std::int32_t TERRAIN_MAXIMUM_LAYERS = 8;

constexpr std::uint32_t TERRAIN_NEWEST_VERSION_MASK = 0xfffffffb;

constexpr std::uint32_t TERRAIN_RESOLUTION_ALIGNMENT_MASK = 0x1f;

constexpr std::uint32_t TERRAIN_LARGEST_SHARED_VALUE_INDEX = 3;

constexpr std::uint32_t TERRAIN_CELL_HEADER_SIZE = 8;

constexpr std::uint32_t TERRAIN_CELL_HEIGHT_SIZE = 2;

constexpr std::array<float, 4> TERRAIN_DEFAULT_SHARED_VALUES = {0.03f, 0.2f, 0.2f, 0.2f};
}

std::uint32_t NoLimits2NewNewTerrainChunk::terrain_shared_value_index(std::uint32_t index, std::uint32_t version, std::uint32_t fallback) {
    auto const clamped = index > TERRAIN_LARGEST_SHARED_VALUE_INDEX ? 0 : index;
    return version != 0 ? clamped : fallback;
}

std::uint32_t NoLimits2NewNewTerrainChunk::identifier() const {
    return chunk_identifier("TERC");
}

namespace {
constexpr std::size_t TERRAIN_SHARED_VALUE_COUNT = 4;

float terrain_shared_value(TerrainValueClusters const& values, std::size_t index) {
    return values.size() > index ? values.value_at(index) : 0.04f;
}

std::uint32_t terrain_weight_byte_count(std::int32_t layer_count) {
    if (layer_count <= 2) {
        return 1;
    }
    if (static_cast<std::uint32_t>(layer_count) <= 4) {
        return 2;
    }
    return static_cast<std::uint32_t>(layer_count) <= 6 ? 3 : 4;
}
}

void NoLimits2NewNewTerrainChunk::write(File* file) const {
    ChunkedFile::write_float(file, extent_x);
    ChunkedFile::write_float(file, extent_z);
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(resolution_x));
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(resolution_z));
    ChunkedFile::write_bool(file, false);
    ChunkedFile::write_padding(file, 0x3);
    ChunkedFile::write_padding(file, 0x3c);
    ChunkedFile::write_path(file, &water.diffuse_texture);
    ChunkedFile::write_path(file, &water.bump_texture);
    ChunkedFile::write_wide_text(file, nullptr);
    ChunkedFile::write_float(file, water.density);
    ChunkedFile::write_float(file, water.diffuse_repeats);
    ChunkedFile::write_float(file, water.wave_strength);
    ChunkedFile::write_float(file, water.reflection);
    ChunkedFile::write_bool(file, water.enabled);
    ChunkedFile::write_float(file, water.height_map_scale);
    ChunkedFile::write_float(file, water.bump_repeats);
    TerrainValueClusters values;
    for (std::int64_t index = 0; index < layer_count; ++index) {
        auto const& layer = layers[static_cast<std::size_t>(index)];
        if (!layer.textures[0].text.empty()) {
            values.add(layer.texture_repeats[0]);
        }
        if (!layer.textures[1].text.empty()) {
            values.add(layer.texture_repeats[1]);
        }
        if (!layer.textures[2].text.empty()) {
            values.add(layer.texture_repeats[2]);
        }
    }
    ChunkedFile::write_uint32(file, 4);
    for (std::size_t index = 0; index < TERRAIN_SHARED_VALUE_COUNT; ++index) {
        ChunkedFile::write_float(file, terrain_shared_value(values, index));
    }
    ChunkedFile::write_bool(file, true);
    ChunkedFile::write_padding(file, 0x12);
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(layer_count));
    for (std::int64_t index = 0; index < layer_count; ++index) {
        auto const& layer = layers[static_cast<std::size_t>(index)];
        ChunkedFile::write_bool(file, layer.autopaint_enabled);
        ChunkedFile::write_unicode_string(file, layer.name);
        ChunkedFile::write_path(file, &layer.textures[0]);
        ChunkedFile::write_path(file, &layer.textures[1]);
        ChunkedFile::write_path(file, &layer.textures[2]);
        ChunkedFile::write_unicode_string(file, layer.listed_paths);
        ChunkedFile::write_path(file, &layer.autoplant_object);
        ChunkedFile::write_uint32(file, values.clamped_index_from_value(layer.texture_repeats[0], TERRAIN_SHARED_VALUE_COUNT));
        ChunkedFile::write_uint32(file, values.clamped_index_from_value(layer.texture_repeats[1], TERRAIN_SHARED_VALUE_COUNT));
        ChunkedFile::write_uint32(file, values.clamped_index_from_value(layer.texture_repeats[2], TERRAIN_SHARED_VALUE_COUNT));
        ChunkedFile::write_float(file, layer.height_trapezoid.points[0]);
        ChunkedFile::write_float(file, layer.height_trapezoid.points[3]);
        ChunkedFile::write_float(file, layer.coverage_and_noise_current ? layer.relative_noise_contrast : 0.0f);
        ChunkedFile::write_float(file, layer.slope_trapezoid.points[0]);
        ChunkedFile::write_float(file, layer.slope_trapezoid.points[3]);
        ChunkedFile::write_float(file, layer.coverage_and_noise_current ? layer.relative_noise_bias : 0.0f);
        ChunkedFile::write_float(file, layer.strength_and_noise_strength[0]);
        ChunkedFile::write_float(file, layer.strength_and_noise_strength[1]);
        ChunkedFile::write_float(file, layer.noise_scale);
        ChunkedFile::write_bool(file, layer.height_map_enabled);
        ChunkedFile::write_float(file, layer.height_map_scale);
        ChunkedFile::write_path(file, &layer.textures[3]);
        ChunkedFile::write_float(file, layer.texture_repeats[0]);
        ChunkedFile::write_float(file, layer.texture_repeats[1]);
        ChunkedFile::write_float(file, layer.texture_repeats[2]);
        ChunkedFile::write_bool(file, layer.coverage_and_noise_current);
        ChunkedFile::write_bool(file, layer.inner_points_given);
        ChunkedFile::write_float(file, layer.height_trapezoid.points[1]);
        ChunkedFile::write_float(file, layer.height_trapezoid.points[2]);
        ChunkedFile::write_float(file, layer.slope_trapezoid.points[1]);
        ChunkedFile::write_float(file, layer.slope_trapezoid.points[2]);
        ChunkedFile::write_padding(file, 0x7);
    }
    ChunkedFile::write_padding(file, 0x40);
    engine::FileCompression compression;
    std::int64_t compressed_size = 0;
    std::int64_t uncompressed_size = 0;
    std::int64_t position = 0;
    {
        auto memory = engine::intern::create_memory_file(engine::FilePath{}, 0, nullptr, false);
        memory->open_for_writing();
        ChunkedFile::write_uint32(memory.get(), static_cast<std::uint32_t>(width));
        ChunkedFile::write_uint32(memory.get(), static_cast<std::uint32_t>(height));
        if (height >= 1 && width >= 1) {
            auto const* const data = cells.data();
            std::uint32_t previous_height = 0;
            for (std::int32_t row = 0; row < height; ++row) {
                for (std::int32_t column = 0; column < width; ++column) {
                    auto const current_height = data[static_cast<std::size_t>(row) * static_cast<std::uint32_t>(width) + static_cast<std::size_t>(column)].height;
                    ChunkedFile::write_uint16(memory.get(), static_cast<std::uint16_t>(current_height - previous_height));
                    previous_height = current_height;
                }
            }
            auto const byte_count = terrain_weight_byte_count(layer_count);
            for (std::int32_t row = 0; row < height; ++row) {
                for (std::int32_t column = 0; column < width; ++column) {
                    auto const packed =
                        data[static_cast<std::size_t>(row) * static_cast<std::uint32_t>(width) + static_cast<std::size_t>(column)].layer_weights;
                    for (std::uint32_t byte_index = 0; byte_index < byte_count; ++byte_index) {
                        ChunkedFile::write_uint8(memory.get(), static_cast<std::uint8_t>(packed >> (byte_index * 8)));
                    }
                }
            }
        }
        memory->close();
        memory->open_for_reading();
        auto const memory_size = memory->size();
        ASSERT(memory_size < std::int64_t(UINT32_MAX));
        file->write_uint32_big_endian(static_cast<std::uint32_t>(memory_size));
        position = file->tell();
        file->write_uint32_big_endian(0);
        if (!compression.compress(memory.get(), file, engine::CompressionFormat::zlib, &compressed_size, &uncompressed_size, nullptr)) {
            ChunkedFile::throw_cannot_write_data();
        }
        ASSERT(compressed_size < std::int64_t(UINT32_MAX));
        memory->close();
    }
    auto const end_position = file->tell();
    file->seek(position, engine::SeekOrigin::begin);
    file->write_uint32_big_endian(static_cast<std::uint32_t>(compressed_size));
    file->seek(end_position, engine::SeekOrigin::begin);
}

void NoLimits2NewNewTerrainChunk::read(File* file) {
    extent_x = ChunkedFile::read_float(file);
    extent_z = ChunkedFile::read_float(file);
    if (extent_x <= 0.0f || extent_z <= 0.0f) {
        ChunkedFile::throw_invalid_data(nullptr);
    }
    resolution_x = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    resolution_z = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    if (resolution_x != resolution_z || resolution_z <= 0 ||
        (static_cast<std::uint32_t>(resolution_z) & TERRAIN_RESOLUTION_ALIGNMENT_MASK) != 0) {
        ChunkedFile::throw_invalid_data(nullptr);
    }
    ChunkedFile::read_bool(file);
    ChunkedFile::skip(file, 0x3);
    ChunkedFile::skip(file, 0x3c);
    ChunkedFile::read_path(file, &water.diffuse_texture);
    ChunkedFile::read_path(file, &water.bump_texture);
    ChunkedFile::read_wide_text(file, nullptr);
    water.density = ChunkedFile::read_float(file);
    water.diffuse_repeats = ChunkedFile::read_float(file);
    auto const strength = ChunkedFile::read_float(file);
    water.wave_strength = strength > 0.0f ? std::fmin(strength, 1.0f) : 0.0f;
    water.reflection = ChunkedFile::read_float(file);
    water.enabled = ChunkedFile::read_bool(file);
    water.height_map_scale = ChunkedFile::read_float(file);
    water.bump_repeats = ChunkedFile::read_float(file);
    auto const version = ChunkedFile::read_uint32(file);
    if ((version & TERRAIN_NEWEST_VERSION_MASK) != 0) {
        ChunkedFile::throw_invalid_data(nullptr);
    }
    std::array<float, 4> shared_values;
    shared_values[0] = ChunkedFile::read_float(file);
    shared_values[1] = ChunkedFile::read_float(file);
    shared_values[2] = ChunkedFile::read_float(file);
    shared_values[3] = ChunkedFile::read_float(file);
    if (version == 0) {
        shared_values = TERRAIN_DEFAULT_SHARED_VALUES;
    }
    auto const layers_override_shared_values = ChunkedFile::read_bool(file);
    ChunkedFile::skip(file, 0x12);
    layer_count = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    if (static_cast<std::uint32_t>(layer_count) - 1 > static_cast<std::uint32_t>(TERRAIN_MAXIMUM_LAYERS - 1)) {
        ChunkedFile::throw_invalid_data(nullptr);
    }
    for (std::int64_t index = 0; index < layer_count; ++index) {
        auto& layer = layers[static_cast<std::size_t>(index)];
        layer.autopaint_enabled = ChunkedFile::read_bool(file);
        ChunkedFile::read_unicode_string(file, layer.name);
        ChunkedFile::read_path(file, &layer.textures[0]);
        ChunkedFile::read_path(file, &layer.textures[1]);
        ChunkedFile::read_path(file, &layer.textures[2]);
        ChunkedFile::read_unicode_string(file, layer.listed_paths);
        ChunkedFile::read_path(file, &layer.autoplant_object);
        layer.texture_repeats[0] = shared_values[terrain_shared_value_index(ChunkedFile::read_uint32(file), version, 0)];
        layer.texture_repeats[1] = shared_values[terrain_shared_value_index(ChunkedFile::read_uint32(file), version, 1)];
        layer.texture_repeats[2] = shared_values[terrain_shared_value_index(ChunkedFile::read_uint32(file), version, 1)];
        layer.height_trapezoid.points[0] = ChunkedFile::read_float(file);
        layer.height_trapezoid.points[3] = ChunkedFile::read_float(file);
        layer.relative_noise_contrast = ChunkedFile::read_float(file);
        layer.slope_trapezoid.points[0] = ChunkedFile::read_float(file);
        layer.slope_trapezoid.points[3] = ChunkedFile::read_float(file);
        layer.relative_noise_bias = ChunkedFile::read_float(file);
        layer.strength_and_noise_strength[0] = ChunkedFile::read_float(file);
        layer.strength_and_noise_strength[1] = ChunkedFile::read_float(file);
        layer.noise_scale = ChunkedFile::read_float(file);
        layer.height_map_enabled = ChunkedFile::read_bool(file);
        layer.height_map_scale = ChunkedFile::read_float(file);
        ChunkedFile::read_path(file, &layer.textures[3]);
        auto const first_override = ChunkedFile::read_float(file);
        auto const second_override = ChunkedFile::read_float(file);
        auto const third_override = ChunkedFile::read_float(file);
        if (layers_override_shared_values) {
            layer.texture_repeats[0] = first_override;
            layer.texture_repeats[1] = second_override;
            layer.texture_repeats[2] = third_override;
        }
        layer.coverage_and_noise_current = ChunkedFile::read_bool(file);
        layer.inner_points_given = ChunkedFile::read_bool(file);
        layer.height_trapezoid.points[1] = ChunkedFile::read_float(file);
        layer.height_trapezoid.points[2] = ChunkedFile::read_float(file);
        layer.slope_trapezoid.points[1] = ChunkedFile::read_float(file);
        layer.slope_trapezoid.points[2] = ChunkedFile::read_float(file);
        ChunkedFile::skip(file, 0x7);
        if (!layer.coverage_and_noise_current) {
            layer.relative_noise_contrast = 0.0f;
            layer.relative_noise_bias = 0.0f;
        }
    }
    ChunkedFile::skip(file, 0x40);
    auto const uncompressed_size = ChunkedFile::read_uint32(file);
    auto const compressed_size = ChunkedFile::read_uint32(file);
    auto const weight_bytes = static_cast<std::uint32_t>((layer_count + 1) / 2);
    auto const vertex_stride = static_cast<std::uint32_t>(resolution_x) + 1;
    auto const vertex_count = vertex_stride * static_cast<std::uint32_t>(resolution_z) + vertex_stride;
    if (uncompressed_size != vertex_count * (weight_bytes + TERRAIN_CELL_HEIGHT_SIZE) + TERRAIN_CELL_HEADER_SIZE) {
        ChunkedFile::throw_invalid_data(nullptr);
    }
    auto memory = engine::intern::create_memory_file(engine::FilePath{}, 0, nullptr, false);
    memory->open_for_writing();
    engine::FileCompression compression;
    compression.decompress(file, compressed_size, memory.get(), engine::CompressionFormat::zlib);
    memory->close();
    if (compression.failed) {
        ChunkedFile::throw_invalid_data(nullptr);
    }
    if (memory->size() != static_cast<std::int64_t>(uncompressed_size)) {
        ChunkedFile::throw_invalid_data(nullptr);
    }
    memory->open_for_reading();
    width = static_cast<std::int32_t>(ChunkedFile::read_uint32(memory.get()));
    height = static_cast<std::int32_t>(ChunkedFile::read_uint32(memory.get()));
    if (width != height || height != resolution_x + 1) {
        ChunkedFile::throw_invalid_data(nullptr);
    }
    cells.resize(static_cast<std::uint32_t>(height) * static_cast<std::uint32_t>(height));
    if (height >= 1 && width >= 1) {
        std::uint32_t height_sum = 0;
        for (std::int32_t row = 0; row < height; ++row) {
            for (std::int32_t column = 0; column < width; ++column) {
                height_sum += ChunkedFile::read_uint16(memory.get());
                cells[static_cast<std::size_t>(row) * static_cast<std::uint32_t>(width) + static_cast<std::size_t>(column)].height =
                    static_cast<std::uint16_t>(height_sum);
            }
        }
        for (std::int32_t row = 0; row < height; ++row) {
            for (std::int32_t column = 0; column < width; ++column) {
                std::uint32_t packed = ChunkedFile::read_uint8(memory.get());
                if (layer_count >= 3) {
                    packed = (packed & 0xffff00ffu) | static_cast<std::uint32_t>(ChunkedFile::read_uint8(memory.get())) << 8;
                    if (layer_count >= 5) {
                        packed = (packed & 0xff00ffffu) | static_cast<std::uint32_t>(ChunkedFile::read_uint8(memory.get())) << 16;
                        if (layer_count >= 7) {
                            packed = (packed & 0x00ffffffu) | static_cast<std::uint32_t>(ChunkedFile::read_uint8(memory.get())) << 24;
                        }
                    }
                }
                cells[static_cast<std::size_t>(row) * static_cast<std::uint32_t>(width) + static_cast<std::size_t>(column)].layer_weights = packed;
            }
        }
    }
    memory->close();
}

ChunkedFileChunk* NoLimits2NewNewTerrainChunk::create_sub_chunk(File*, std::uint32_t sub_identifier, std::uint32_t, engine::ChunkedFileChunkOwner*) {
    switch (sub_identifier) {
    case chunk_identifier("TERD"):
        return append_new_chunk<NoLimits2TerrainExtraLayerData>(extra_layer_data);
    case chunk_identifier("TERE"):
        return append_new_chunk<NoLimits2TerrainUserLayerData>(user_layer_data);
    default:
        return nullptr;
    }
}

ChunkedFileChunk* NoLimits2NewNewTerrainChunk::sub_chunk(File*, std::uint32_t index, engine::ChunkedFileChunkOwner*) const {
    auto const extra_count = checked_count(extra_layer_data.size(), MAXIMUM_TABLE_ENTRY_COUNT);
    if (index < extra_count) {
        return extra_layer_data[index].get();
    }
    index -= extra_count;
    if (index < checked_count(user_layer_data.size(), MAXIMUM_TABLE_ENTRY_COUNT)) {
        return user_layer_data[index].get();
    }
    return nullptr;
}
}
