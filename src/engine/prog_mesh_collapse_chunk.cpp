#include "engine/prog_mesh_collapse_chunk.hpp"

#include "engine/allege.hpp"
#include "engine/chunked_file.hpp"
#include "engine/prog_mesh_object.hpp"
#include "engine/render_object.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace engine {
ProgMeshCollapseChunk::ProgMeshCollapseChunk(ProgMeshObject* new_object) {
    object = new_object;
}

ProgMeshCollapseChunk::~ProgMeshCollapseChunk() {

}

std::uint32_t ProgMeshCollapseChunk::identifier() const {
    return 0x504d434c;
}

void ProgMeshCollapseChunk::write(File* file) const {
    auto const collapse_count = object->collapses.size();
    ASSERT(collapse_count < INT32_MAX);
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(collapse_count));
    if (static_cast<std::uint32_t>(collapse_count) == 0) {
        return;
    }
    for (std::size_t collapse_position = 0; collapse_position != collapse_count; ++collapse_position) {
        auto* const collapse = object->collapses[collapse_position].get();
        auto const change_count = collapse->vertex_changes.size();
        ASSERT(change_count < std::size_t(INT32_MAX));
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(change_count));
        if (static_cast<std::uint32_t>(change_count) != 0) {
            for (std::size_t change_position = 0; change_position != change_count; ++change_position) {
                auto const& change = collapse->vertex_changes[change_position];
                std::int32_t group_index = 0;
                auto const sub_index = object->find_sub_object(change.sub_object, &group_index);
                ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(group_index));
                ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(sub_index));
                auto const corner_index = static_cast<std::uint32_t>(change.face * 3 + change.corner);
                ChunkedFile::write_uint32(file, corner_index);
                ChunkedFile::write_uint16(file, static_cast<std::uint16_t>(change.collapsed_vertex - change.sub_object->base_vertex));
            }
        }
        auto const removal_count = collapse->face_removals.size();
        ASSERT(removal_count < INT32_MAX);
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(removal_count));
        for (auto const& removal : collapse->face_removals) {
            std::int32_t group_index = 0;
            auto const sub_index = object->find_sub_object(removal.sub_object, &group_index);
            ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(group_index));
            ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(sub_index));
        }
    }
}

void ProgMeshCollapseChunk::read(File* file) {
    auto const group_total = object->groups.size();
    if (static_cast<std::int32_t>(group_total) >= 1) {
        for (std::uint32_t group_position = 0; group_position != static_cast<std::uint32_t>(group_total); ++group_position) {
            for (auto* const sub_object : object->groups[group_position]->sub_objects) {
                auto const face_total = sub_object->faces.size();
                ASSERT(face_total < std::size_t(INT32_MAX));
                sub_object->last_face = static_cast<std::int32_t>(face_total) - 1;
            }
        }
    }
    auto const collapse_total = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    if (collapse_total < 1) {
        return;
    }
    for (std::int32_t collapse_position = 0; collapse_position != collapse_total; ++collapse_position) {
        auto collapse_guard = std::make_unique<ProgMeshCollapse>();
        auto* const collapse = collapse_guard.get();
        object->collapses.push_back(std::move(collapse_guard));
        auto const change_total = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
        if (change_total >= 1) {
            for (std::int32_t change_position = 0; change_position != change_total; ++change_position) {
                auto const group_value = ChunkedFile::read_uint32(file);
                auto const sub_value = ChunkedFile::read_uint32(file);
                auto const corner_value = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
                auto const vertex_value = ChunkedFile::read_uint16(file);
                auto* const sub_object = object->checked_sub_object(group_value, sub_value);
                auto const collapsed_vertex = static_cast<std::uint16_t>(sub_object->base_vertex + vertex_value);
                auto const face = corner_value / 3;
                auto const corner = corner_value - face * 3;
                collapse->add_vertex_change(sub_object, face, corner, collapsed_vertex);
            }
        }
        auto const removal_total = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
        if (removal_total >= 1) {
            for (std::int32_t removal_position = 0; removal_position != removal_total; ++removal_position) {
                auto const group_value = ChunkedFile::read_uint32(file);
                auto const sub_value = ChunkedFile::read_uint32(file);
                auto* const sub_object = object->checked_sub_object(group_value, sub_value);
                collapse->add_face_removal(sub_object, sub_object->last_face);
                sub_object->last_face = sub_object->last_face - 1;
            }
        }
    }
}
}
