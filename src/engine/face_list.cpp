#include "engine/face_list.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/material.hpp"
#include "engine/mesh_strip.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_mesh.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace engine {
FaceList::~FaceList() = default;

std::size_t FaceList::triangle_count() const {
    std::int64_t total = face_count();
    for (auto const& strip : strips) {
        total = total + strip.vertex_count - 2;
    }
    ASSERT(static_cast<std::uint64_t>(total) < std::numeric_limits<std::int32_t>::max());
    return static_cast<std::size_t>(total);
}

std::array<std::int32_t, 3> FaceList::triangle_vertex_indices(std::int32_t index) const {
    auto const direct_count = face_count();
    if (index - direct_count < 0) {
        return face(index)->vertices;
    }
    auto strip = strips.begin();
    ASSERT(strip != strips.end());
    auto position = index - direct_count;
    for (;;) {
        auto const remaining = position - (strip->vertex_count - 2);
        if (remaining < 0) {
            break;
        }
        ++strip;
        position = remaining;
        ASSERT(strip != strips.end());
    }
    auto const* const strip_vertices = strip->vertices.data() + position;
    if ((position & 1) != 0) {
        return {strip_vertices[2], strip_vertices[1], strip_vertices[0]};
    }
    return {strip_vertices[0], strip_vertices[1], strip_vertices[2]};
}

void FaceList::set_fade(bool negative, float value) {
    auto const upper = std::fmin(value, 0.99f);
    auto const clamped = value > 0.01f ? upper : 0.01f;
    fade = negative ? -clamped : clamped;
}

void FaceList::add_strip(RefObject* material, std::int32_t vertex_count, std::int32_t const* indices, std::int32_t offset) {
    if (vertex_count < 3) {
        return;
    }
    auto const count = static_cast<std::uint32_t>(vertex_count);
    auto& strip = strips.emplace_back();
    strip.vertex_count = vertex_count;
    strip.material = IntrusivePointer<RefObject>::retained(material);
    strip.vertices.resize(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        strip.vertices[index] = static_cast<std::int32_t>(static_cast<std::uint32_t>(indices[index]) + static_cast<std::uint32_t>(offset));
    }
}

void FaceList::triangle(std::int32_t index, std::array<std::int32_t, 3>& vertices, IntrusivePointer<RefObject>* material) const {
    auto const direct_count = face_count();
    RefObject* triangle_material = nullptr;
    if (direct_count > index) {
        auto const* const direct = face(index);
        vertices = direct->vertices;
        triangle_material = direct->material.get();
    } else {
        auto strip = strips.begin();
        ASSERT(strip != strips.end());
        auto position = index - direct_count;
        for (;;) {
            auto const remaining = position - (strip->vertex_count - 2);
            if (remaining < 0) {
                break;
            }
            ++strip;
            position = remaining;
            ASSERT(strip != strips.end());
        }
        auto const* const strip_vertices = strip->vertices.data() + position;
        if ((position & 1) != 0) {
            vertices[0] = strip_vertices[2];
            vertices[1] = strip_vertices[1];
            vertices[2] = strip_vertices[0];
        } else {
            vertices[0] = strip_vertices[0];
            vertices[1] = strip_vertices[1];
            vertices[2] = strip_vertices[2];
        }
        triangle_material = strip->material.get();
    }
    if (material != nullptr && material->get() != triangle_material) {
        *material = IntrusivePointer<RefObject>::retained(triangle_material);
    }
}

bool FaceList::triangle_material_flags(std::int32_t index, std::array<std::int32_t, 3>& vertices, std::int32_t& flags) const {
    auto const direct_count = face_count();
    RefObject* triangle_material = nullptr;
    if (direct_count > index) {
        auto const* const direct = face(index);
        vertices = direct->vertices;
        triangle_material = direct->material.get();
    } else {
        auto strip = strips.begin();
        ASSERT(strip != strips.end());
        auto position = index - direct_count;
        for (;;) {
            auto const remaining = position - (strip->vertex_count - 2);
            if (remaining < 0) {
                break;
            }
            ++strip;
            position = remaining;
            ASSERT(strip != strips.end());
        }
        auto const* const strip_vertices = strip->vertices.data() + position;
        if ((position & 1) != 0) {
            vertices[0] = strip_vertices[2];
            vertices[1] = strip_vertices[1];
            vertices[2] = strip_vertices[0];
        } else {
            vertices[0] = strip_vertices[0];
            vertices[1] = strip_vertices[1];
            vertices[2] = strip_vertices[2];
        }
        triangle_material = strip->material.get();
    }
    flags = triangle_material != nullptr ? static_cast<std::int32_t>(static_cast<Material const*>(triangle_material)->flags) : 0;
    return triangle_material != nullptr;
}

bool FaceList::search_node(std::int32_t count, std::int32_t source_index, std::int32_t* indices) const {
    auto const* const first = face(0);
    if (first->contains_vertex(source_index)) {
        if (count < 2) {
            return false;
        }
        if (first->merge_faces(face(1), indices)) {
            return true;
        }
    } else if (count == 1) {
        return false;
    }
    for (std::int32_t index = 1; index != count; ++index) {
        auto const* const candidate = face(index);
        if (!candidate->contains_vertex(source_index)) {
            continue;
        }
        if (face(index - 1)->merge_faces(candidate, indices)) {
            return true;
        }
        if (index >= count - 1) {
            continue;
        }
        if (candidate->merge_faces(face(index + 1), indices)) {
            return true;
        }
    }
    return false;
}
}
