#include "engine/collada/triangle_accumulator.hpp"

#include "engine/allege.hpp"
#include "engine/collada/collada_conversion.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/material.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace engine::collada {
void TriangleAccumulator::repair_zero_normals() {
    auto repaired = false;
    for (auto& entry : entries) {
        auto const first_index = static_cast<std::size_t>(static_cast<std::int64_t>(entry.vertices[0]));
        auto const second_index = static_cast<std::size_t>(static_cast<std::int64_t>(entry.vertices[1]));
        auto const third_index = static_cast<std::size_t>(static_cast<std::int64_t>(entry.vertices[2]));
        if (unique.vertices[first_index].has_normal() && unique.vertices[second_index].has_normal() && unique.vertices[third_index].has_normal()) {
            continue;
        }
        auto const first_position_index = unique.position_indices[first_index];
        Vertex first = unique.vertices[first_index];
        auto const second_position_index = unique.position_indices[second_index];
        Vertex second = unique.vertices[second_index];
        auto const third_position_index = unique.position_indices[third_index];
        Vertex third = unique.vertices[third_index];
        Vector3<float> normal;
        triangle_normal(first.position, second.position, third.position, normal);
        first.normal = normal;
        entry.vertices[0] = static_cast<std::int32_t>(unique.add_vertex(first, first_position_index));
        second.normal = normal;
        entry.vertices[1] = static_cast<std::int32_t>(unique.add_vertex(second, second_position_index));
        third.normal = normal;
        entry.vertices[2] = static_cast<std::int32_t>(unique.add_vertex(third, third_position_index));
        repaired = true;
    }
    if (!repaired) {
        return;
    }
    VertexAccumulator rebuilt;
    for (auto& entry : entries) {
        for (auto& index : entry.vertices) {
            auto const source_index = static_cast<std::size_t>(static_cast<std::int64_t>(index));
            auto const position_index = unique.position_indices[source_index];
            Vertex const vertex = unique.vertices[source_index];
            index = static_cast<std::int32_t>(rebuilt.add_vertex(vertex, position_index));
        }
    }
    std::swap(unique.indices, rebuilt.indices);
    std::swap(unique.vertices, rebuilt.vertices);
    std::swap(unique.position_indices, rebuilt.position_indices);
}

StandardFace& TriangleAccumulator::append_default_entry() {
    return entries.emplace_back();
}

IntrusivePointer<RefObject> TriangleAccumulator::material_for_symbol(std::string const& symbol) {
    for (auto const& entry : materials) {
        auto* const material = static_cast<engine::Material*>(entry.get());
        if (material->name == symbol) {
            return entry;
        }
    }
    auto created = engine::Material::create();
    auto* const material = created.get();
    material->reset();
    material->set_name(symbol);
    materials.push_back(IntrusivePointer<RefObject>::retained(material));
    return IntrusivePointer<RefObject>(created.release_ownership());
}
}
