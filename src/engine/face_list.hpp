#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/mesh_strip.hpp"
#include "engine/ref_object.hpp"
#include "engine/standard_face.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <vector>

namespace engine {
struct FaceList {
    FaceList() = default;
    FaceList(FaceList const&) = delete;
    FaceList& operator=(FaceList const&) = delete;
    virtual ~FaceList();
    virtual std::int32_t face_count() const = 0;
    virtual StandardFace* face(std::int32_t index) const = 0;

    std::unique_ptr<FaceList> next;
    std::vector<MeshStrip> strips;
    float distance = std::numeric_limits<float>::max();
    float fade = 0.3f;

    std::size_t triangle_count() const;
    std::array<std::int32_t, 3> triangle_vertex_indices(std::int32_t index) const;
    bool search_node(std::int32_t count, std::int32_t source_index, std::int32_t* indices) const;
    void set_fade(bool negative, float value);
    void add_strip(RefObject* material, std::int32_t vertex_count, std::int32_t const* indices, std::int32_t offset);
    void triangle(std::int32_t index, std::array<std::int32_t, 3>& vertices, IntrusivePointer<RefObject>* material) const;
    bool triangle_material_flags(std::int32_t index, std::array<std::int32_t, 3>& vertices, std::int32_t& flags) const;
};
}
