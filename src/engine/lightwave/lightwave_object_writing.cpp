#include "engine/allege.hpp"
#include "engine/csv_helper.hpp"
#include "engine/file.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/lightwave/lightwave_chunk_id.hpp"
#include "engine/lightwave/lightwave_export.hpp"
#include "engine/lightwave/lightwave_object_loader.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine {

namespace {

using lightwave::chunk_id;

std::int64_t begin_chunk(File& file, std::uint32_t id) {
    file.write_uint32_big_endian(id);
    auto const position = file.tell();
    file.write_uint32_big_endian(0);
    return position;
}

void end_chunk(File& file, std::int64_t position) {
    auto const end = file.tell();
    file.seek(position, SeekOrigin::begin);
    auto const size = end - position;
    ASSERT(size >= 4 && size - 4 <= UINT32_MAX);
    file.write_uint32_big_endian(static_cast<std::uint32_t>(size - 4));
    file.seek(end, SeekOrigin::begin);
}

std::int64_t begin_sub_chunk(File& file, std::uint32_t id) {
    file.write_uint32_big_endian(id);
    auto const position = file.tell();
    file.write_uint16_big_endian(0);
    return position;
}

void end_sub_chunk(File& file, std::int64_t position) {
    auto const end = file.tell();
    file.seek(position, SeekOrigin::begin);
    auto const size = end - position;
    ASSERT(size >= 2 && size - 2 <= UINT16_MAX);
    file.write_uint16_big_endian(static_cast<std::uint16_t>(size - 2));
    file.seek(end, SeekOrigin::begin);
}

void write_vx(File& file, std::uint64_t value) {
    if ((value >> 8) <= 0xfe) {
        file.write_uint16_big_endian(static_cast<std::uint16_t>(value));
        return;
    }
    if ((value >> 24) != 0) {
        throw_runtime_exception("writeVXAtom: Value too large");
    }
    file.write_uint32_big_endian(static_cast<std::uint32_t>(value) | 0xff000000);
}

void write_padded_text(File& file, char const* text, std::size_t length) {
    constexpr std::array<char, 2> PADDING = {};
    file.write(text, length, 1);
    file.write(PADDING.data(), 2 - (length & 1), 1);
}

void write_padded_string(File& file, std::string const& text) {
    write_padded_text(file, text.c_str(), text.size());
}

void write_vector(File& file, Vector3<float> const& vector) {
    file.write_float_big_endian(vector.x);
    file.write_float_big_endian(vector.y);
    file.write_float_big_endian(vector.z);
}

void write_texture_map_vector(File& file, std::uint32_t id, Vector3<float> const& vector) {
    auto const position = begin_sub_chunk(file, id);
    write_vector(file, vector);
    file.write_uint16_big_endian(0);
    end_sub_chunk(file, position);
}

void write_float_sub_chunk(File& file, std::uint32_t id, float value) {
    auto const position = begin_sub_chunk(file, id);
    file.write_float_big_endian(value);
    file.write_uint16_big_endian(0);
    end_sub_chunk(file, position);
}

void write_wrap_block(File& file, lightwave::IMAPSurfaceBlock_LWO2* block) {
    auto const block_position = begin_sub_chunk(file, chunk_id("BLOK"));
    auto const image_map_position = begin_sub_chunk(file, chunk_id("IMAP"));
    auto const* const ordinal = block->ordinal.c_str();
    write_padded_text(file, ordinal, std::strlen(ordinal));
    file.write_uint32_big_endian(chunk_id("CHAN"));
    file.write_uint16_big_endian(4);
    file.write_uint32_big_endian(chunk_id("COLR"));
    file.write_uint32_big_endian(chunk_id("ENAB"));
    file.write_uint16_big_endian(2);
    file.write_uint16_big_endian(block->enabled);
    file.write_uint32_big_endian(chunk_id("NEGA"));
    file.write_uint16_big_endian(2);
    file.write_uint16_big_endian(0);
    end_sub_chunk(file, image_map_position);
    auto const texture_map_position = begin_sub_chunk(file, chunk_id("TMAP"));
    write_texture_map_vector(file, chunk_id("CNTR"), block->center);
    write_texture_map_vector(file, chunk_id("SIZE"), block->size);
    write_texture_map_vector(file, chunk_id("ROTA"), block->rotation);
    auto const falloff_position = begin_sub_chunk(file, chunk_id("FALL"));
    file.write_uint16_big_endian(0);
    write_vector(file, {});
    file.write_uint16_big_endian(0);
    end_sub_chunk(file, falloff_position);
    auto const reference_position = begin_sub_chunk(file, chunk_id("OREF"));
    write_padded_text(file, "", 0);
    end_sub_chunk(file, reference_position);
    auto const coordinate_system_position = begin_sub_chunk(file, chunk_id("CSYS"));
    file.write_uint16_big_endian(0);
    end_sub_chunk(file, coordinate_system_position);
    end_sub_chunk(file, texture_map_position);
    file.write_uint32_big_endian(chunk_id("PROJ"));
    file.write_uint16_big_endian(2);
    file.write_uint16_big_endian(static_cast<std::uint16_t>(block->projection));
    file.write_uint32_big_endian(chunk_id("AXIS"));
    file.write_uint16_big_endian(2);
    file.write_uint16_big_endian(static_cast<std::uint16_t>(block->axis));
    auto const image_position = begin_sub_chunk(file, chunk_id("IMAG"));
    write_vx(file, static_cast<std::uint32_t>(block->image));
    end_sub_chunk(file, image_position);
    file.write_uint32_big_endian(chunk_id("WRAP"));
    file.write_uint16_big_endian(4);
    file.write_uint16_big_endian(1);
    file.write_uint16_big_endian(1);
    auto const opacity_position = begin_sub_chunk(file, chunk_id("OPAC"));
    file.write_uint16_big_endian(static_cast<std::uint16_t>(block->opacity_type));
    file.write_float_big_endian(block->opacity);
    file.write_uint16_big_endian(0);
    end_sub_chunk(file, opacity_position);
    write_float_sub_chunk(file, chunk_id("WRPW"), 1.0f);
    write_float_sub_chunk(file, chunk_id("WRPH"), 1.0f);
    file.write_uint32_big_endian(chunk_id("AAST"));
    file.write_uint16_big_endian(6);
    file.write_uint16_big_endian(1);
    file.write_float_big_endian(1.0f);
    file.write_uint32_big_endian(chunk_id("PIXB"));
    file.write_uint16_big_endian(2);
    file.write_uint16_big_endian(1);
    if (block->projection == lightwave::ImageProjection_LWO2::uv) {
        auto const uv_map_position = begin_sub_chunk(file, chunk_id("VMAP"));
        auto const* const uv_map = block->uv_map_name();
        write_padded_text(file, uv_map, std::strlen(uv_map));
        end_sub_chunk(file, uv_map_position);
    }
    end_sub_chunk(file, block_position);
}

void write_uv_maps(File& file, lightwave::Object_LWO2* object, lightwave::PointList_LWO2* points) {
    for (auto const& map : object->uv_maps) {
        if (map->points != points) {
            continue;
        }
        auto const position = begin_chunk(file, chunk_id("VMAP"));
        file.write_uint32_big_endian(chunk_id("TXUV"));
        file.write_uint16_big_endian(2);
        write_padded_string(file, map->name);
        auto const count = points->count;
        for (std::int32_t index = 0; index < count; ++index) {
            write_vx(file, static_cast<std::uint64_t>(index));
            file.write_float_big_endian(map->values[index].u);
            file.write_float_big_endian(map->values[index].v);
        }
        end_chunk(file, position);
    }
}

void write_rgba_maps(File& file, lightwave::Object_LWO2* object, lightwave::PointList_LWO2* points) {
    for (auto const& map : object->rgba_maps) {
        if (map->points != points) {
            continue;
        }
        auto const position = begin_chunk(file, chunk_id("VMAP"));
        file.write_uint32_big_endian(chunk_id("RGBA"));
        file.write_uint16_big_endian(4);
        write_padded_string(file, map->name);
        auto const count = points->count;
        for (std::int32_t index = 0; index < count; ++index) {
            write_vx(file, static_cast<std::uint64_t>(index));
            file.write_float_big_endian(map->values[index].red);
            file.write_float_big_endian(map->values[index].green);
            file.write_float_big_endian(map->values[index].blue);
            file.write_float_big_endian(map->values[index].alpha);
        }
        end_chunk(file, position);
    }
}

void write_discontinuous_uv_maps(File& file, lightwave::Object_LWO2* object, lightwave::PolygonList_LWO2* polygons) {
    for (auto const& map : object->discontinuous_uv_maps) {
        if (map->polygons != polygons) {
            continue;
        }
        auto const position = begin_chunk(file, chunk_id("VMAD"));
        file.write_uint32_big_endian(chunk_id("TXUV"));
        file.write_uint16_big_endian(2);
        write_padded_string(file, map->name);
        auto const count = static_cast<std::int32_t>(map->values.size());
        for (std::int32_t index = 0; index < count; ++index) {
            auto const& value = map->values[static_cast<std::size_t>(index)];
            write_vx(file, static_cast<std::uint32_t>(value.point));
            write_vx(file, static_cast<std::uint32_t>(value.polygon));
            file.write_float_big_endian(value.u);
            file.write_float_big_endian(value.v);
        }
        end_chunk(file, position);
    }
}

void write_polygon_list(File& file, lightwave::Object_LWO2* object, std::map<lightwave::Surface_LWO2*, std::int32_t> const& surface_indices,
                        lightwave::PolygonList_LWO2* list) {
    auto const polygons_position = begin_chunk(file, chunk_id("POLS"));
    file.write_uint32_big_endian(chunk_id("FACE"));
    auto const polygon_count = static_cast<std::int32_t>(list->polygons.size());
    for (std::int32_t index = 0; index < polygon_count; ++index) {
        auto* const polygon = list->polygons[static_cast<std::size_t>(index)].get();
        auto const vertex_count = polygon->vertex_count;
        file.write_uint16_big_endian(static_cast<std::uint16_t>(vertex_count));
        auto const* const vertices = polygon->vertices.data();
        for (std::int32_t vertex = 0; vertex < vertex_count; ++vertex) {
            write_vx(file, vertices[vertex]);
        }
    }
    end_chunk(file, polygons_position);
    auto const tags_position = begin_chunk(file, chunk_id("PTAG"));
    file.write_uint32_big_endian(chunk_id("SURF"));
    if (polygon_count >= 1 && !surface_indices.empty()) {
        for (std::int32_t index = 0; index < polygon_count; ++index) {
            auto const found = surface_indices.find(list->polygons[static_cast<std::size_t>(index)]->surface);
            if (found == surface_indices.end()) {
                continue;
            }
            write_vx(file, static_cast<std::uint64_t>(index));
            file.write_uint16_big_endian(static_cast<std::uint16_t>(found->second));
        }
    }
    end_chunk(file, tags_position);
    write_discontinuous_uv_maps(file, object, list);
}

void write_still_clip(File& file, lightwave::StillClip_LWO2* clip) {
    auto const clip_position = begin_chunk(file, chunk_id("CLIP"));
    file.write_uint32_big_endian(static_cast<std::uint32_t>(clip->index));
    auto const still_position = begin_sub_chunk(file, chunk_id("STIL"));
    write_padded_string(file, clip->file_name);
    end_sub_chunk(file, still_position);
    end_chunk(file, clip_position);
}

void write_object_body(JobState& job, File& file, lightwave::Object_LWO2* object) {
    std::map<lightwave::Surface_LWO2*, std::int32_t> surface_indices;
    file.write_uint32_big_endian(chunk_id("FORM"));
    file.write_uint32_big_endian(0);
    file.write_uint32_big_endian(chunk_id("LWO2"));
    auto const surface_count = static_cast<std::int32_t>(object->surfaces.size());
    if (!object->surfaces.empty()) {
        auto const tags_position = begin_chunk(file, chunk_id("TAGS"));
        for (std::int32_t index = 0; index < surface_count; ++index) {
            auto* const surface = object->surfaces[static_cast<std::size_t>(index)].get();
            surface_indices.try_emplace(surface, index);
            write_padded_string(file, surface->name);
        }
        end_chunk(file, tags_position);
    }
    auto const layer_count = static_cast<std::int32_t>(object->layers.size());
    for (std::int32_t index = 0; index < layer_count; ++index) {
        object->layers[static_cast<std::size_t>(index)]->write_layer(file, object, surface_indices, index);
    }
    object->write_clips(file);
    for (std::int32_t index = 0; index < surface_count; ++index) {
        object->surfaces[static_cast<std::size_t>(index)]->write_surface(file, object);
    }
    auto const size = file.tell();
    if (size >= 0x100000000) {
        job.add_error("Cannot save file: file too large");
    }
    file.seek(4, SeekOrigin::begin);
    file.write_uint32_big_endian(static_cast<std::uint32_t>(size - 8));
}

bool write_object_chunks(ModelLoader const&, JobState& job, lightwave::Object_LWO2* object, File* file) {
    System::take_last_error();
    if (!file->open_for_writing()) {
        job.capture_system_error();
        job.add_error("Cannot save file");
        return false;
    }
    auto result = true;
    try {
        write_object_body(job, *file, object);
    } catch (std::exception const& exception) {
        job.add_error_formatted("%s", exception.what());
        result = false;
    }
    file->close();
    if (job.capture_system_error()) {
        job.add_error("Cannot save file");
        result = false;
    }
    return result;
}

}

void lightwave::Object_LWO2::write_clips(File& file) {
    auto const size = clips.size();
    if (size == 0) {
        return;
    }
    auto const count = std::max<std::size_t>(size, 1);
    for (std::size_t index = 0; index < count; ++index) {
        ASSERT_VECTOR_INDEX(index, clips.size());
        auto* const candidate = clips[index].get();
        if (candidate == nullptr) {
            continue;
        }
        auto* const clip = dynamic_cast<StillClip_LWO2*>(candidate);
        if (clip == nullptr) {
            continue;
        }
        write_still_clip(file, clip);
    }
}

void lightwave::Surface_LWO2::write_surface(File& file, Object_LWO2* object) {
    auto const surface_position = begin_chunk(file, chunk_id("SURF"));
    write_padded_string(file, name);
    write_padded_text(file, "", 0);
    auto const color_position = begin_sub_chunk(file, chunk_id("COLR"));
    write_vector(file, color);
    file.write_uint16_big_endian(0);
    end_sub_chunk(file, color_position);
    write_float_sub_chunk(file, chunk_id("SPEC"), specular);
    write_float_sub_chunk(file, chunk_id("TRAN"), transparency);
    file.write_uint32_big_endian(chunk_id("SMAN"));
    file.write_uint16_big_endian(4);
    file.write_float_big_endian(smoothing_angle);
    auto const side_position = begin_sub_chunk(file, chunk_id("SIDE"));
    file.write_uint16_big_endian(!double_sided ? 0 : 3);
    end_sub_chunk(file, side_position);
    if (has_vertex_color()) {
        auto const vertex_color_position = begin_sub_chunk(file, chunk_id("VCOL"));
        file.write_float_big_endian(vertex_color_intensity);
        file.write_uint16_big_endian(0);
        auto const found = std::ranges::any_of(object->rgba_maps, [&](std::unique_ptr<lightwave::RGBAMap_LWO2> const& map) { return map->name == vertex_color_map; });
        file.write_uint32_big_endian(found ? chunk_id("RGBA") : chunk_id("RGB "));
        write_padded_string(file, vertex_color_map);
        end_sub_chunk(file, vertex_color_position);
    }
    auto const count = static_cast<std::int32_t>(color_blocks.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto* const candidate = color_blocks[static_cast<std::size_t>(index)].get();
        if (candidate == nullptr) {
            continue;
        }
        auto* const block = dynamic_cast<lightwave::IMAPSurfaceBlock_LWO2*>(candidate);
        if (block == nullptr) {
            continue;
        }
        write_wrap_block(file, block);
    }
    end_chunk(file, surface_position);
}

void lightwave::Layer_LWO2::write_layer(File& file, Object_LWO2* object, std::map<Surface_LWO2*, std::int32_t> const& surface_indices, std::int32_t layer_index) {
    auto const layer_position = begin_chunk(file, chunk_id("LAYR"));
    file.write_uint16_big_endian(static_cast<std::uint16_t>(layer_index));
    file.write_uint16_big_endian(0);
    write_vector(file, pivot);
    write_padded_string(file, name);
    if (parent != 0xffff) {
        file.write_uint16_big_endian(parent);
    }
    end_chunk(file, layer_position);
    auto const point_list_count = static_cast<std::int32_t>(point_lists.size());
    for (std::int32_t point_list_index = 0; point_list_index < point_list_count; ++point_list_index) {
        auto* const points = point_lists[static_cast<std::size_t>(point_list_index)].get();
        auto const point_count = points->count;
        file.write_uint32_big_endian(chunk_id("PNTS"));
        file.write_uint32_big_endian(static_cast<std::uint32_t>(point_count * 3 * sizeof(float)));
        for (std::int32_t point = 0; point < point_count; ++point) {
            write_vector(file, points->points[point]);
        }
        write_uv_maps(file, object, points);
        write_rgba_maps(file, object, points);
        auto const polygon_list_count = static_cast<std::int32_t>(polygon_lists.size());
        for (std::int32_t polygon_list_index = 0; polygon_list_index < polygon_list_count; ++polygon_list_index) {
            write_polygon_list(file, object, surface_indices, polygon_lists[static_cast<std::size_t>(polygon_list_index)].get());
        }
    }
}

bool write_lightwave_object(bool* verbose, JobState& job, lightwave::Object_LWO2* object, File* file) {
    lightwave::LightwaveLoader loader;
    loader.model_loader.verbose = *verbose;
    return write_object_chunks(loader.model_loader, job, object, file);
}

}
