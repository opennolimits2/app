#include "engine/allege.hpp"
#include "engine/log_function.hpp"
#include "engine/matrix.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"
#include "engine/vertex_buffer_writer.hpp"
#include "engine/vertex_conversion_scratch.hpp"
#include "engine/vertex_quad_frame.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/vertex_elements.hpp"
#include "engine/vertex_format.hpp"
#include "engine/linear_algebra.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace engine {
namespace {
using Value = std::array<float, 4>;
using Bytes = std::array<std::uint8_t, 4>;
using Transform = Matrix4x3rm<float>;

enum class Outcome {
    pack_as_bytes,
    stored_directly,
};

constexpr float QUAD_RADIUS_FLOOR = 0x1p-10f;
constexpr float QUAD_CORNER_SCALE = 0x1p-24f;
constexpr Bytes DEFAULT_BYTES = {0, 0, 0, 0xff};

struct Context {
    MeshBase* mesh;
    VertexConversionScratch* scratch;
    VertexBufferWriter const* writer;
    std::int32_t source_index;
    Transform const* normal_transform;
    Transform const* position_transform;
    std::vector<std::int32_t> const* bone_table;
    std::size_t bone_limit;
    Vertex vertex;
    bool destination_is_bytes;
    Value value;
    Bytes bytes;

    Vector3<float> transformed_position(Vector3<float> const& point) const;
    Outcome compute_texture_coordinate(std::size_t set);
    template <Vector3<float> const* (MeshBase::*query)(std::int32_t, TangentSpaceCache&) const>
    Outcome compute_tangent_vector();
    Outcome compute_quad_center();
    template <Semantic semantic>
    Outcome compute_quad_frame();
    Outcome compute_conversion_plane();
    Outcome compute_skinning();
    Outcome compute_semantic(std::uint8_t semantic);
};

Vector3<float> Context::transformed_position(Vector3<float> const& point) const {
    Vector3<float> result;
    transform_point_matrix4x3rm_dispatched(*position_transform, point, result);
    return result;
}

void set_vector(Value& value, Vector3<float> const& vector, float last) {
    value = {vector.x, vector.y, vector.z, last};
}


Outcome compute_position(Context& context) {
    auto position = context.vertex.position;
    if (context.position_transform != nullptr) {
        position = context.transformed_position(position);
    }
    set_vector(context.value, position, 1.0f);
    return Outcome::pack_as_bytes;
}

Outcome compute_color(Context& context) {
    std::memcpy(context.bytes.data(), &context.vertex.color, sizeof(context.vertex.color));
    if (!context.destination_is_bytes) {
        unpack_normalized_bytes(4, context.bytes.data(), context.value.data());
    }
    return Outcome::stored_directly;
}

Outcome compute_normal(Context& context) {
    auto normal = context.vertex.normal;
    if (context.normal_transform != nullptr) {
        normal = normalized_rotation(*context.normal_transform, normal);
    } else {
        normal.expand_quarter_length();
    }
    set_vector(context.value, normal, 0.0f);
    return Outcome::pack_as_bytes;
}

Outcome Context::compute_texture_coordinate(std::size_t set) {
    auto const& coordinate = vertex.texture_coordinates[set];
    value = {coordinate.x, coordinate.y, 0.0f, 1.0f};
    return Outcome::pack_as_bytes;
}

template <Vector3<float> const* (MeshBase::*query)(std::int32_t, TangentSpaceCache&) const>
Outcome Context::compute_tangent_vector() {
    auto const* const result = (mesh->*query)(source_index, scratch->tangent_cache);
    auto vector = *result;
    if (normal_transform != nullptr) {
        vector = normalized_rotation(*normal_transform, vector);
    }
    set_vector(value, vector, 0.0f);
    return Outcome::pack_as_bytes;
}

Outcome compute_position_with_back_side(Context& context) {
    auto position = context.vertex.position;
    if (context.position_transform != nullptr) {
        position = context.transformed_position(position);
    }
    auto const& normal = context.vertex.normal;
    auto const normal_length = std::sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
    set_vector(context.value, position, normal_length + -0.25f < 0x1p-14f ? -1.0f : 1.0f);
    return Outcome::pack_as_bytes;
}

Outcome Context::compute_quad_center() {
    VertexQuad quad;
    if (!mesh->find_vertex_quad(source_index, quad, position_transform)) {
        value = {};
        return Outcome::pack_as_bytes;
    }
    auto const& center = quad.center;
    auto const& corner = quad.positions[0];
    auto const offset_x = center.x - corner.x;
    auto const offset_y = center.y - corner.y;
    auto const offset_z = center.z - corner.z;
    auto radius = std::sqrt(offset_x * offset_x + offset_y * offset_y + offset_z * offset_z) * 0.70710678f;
    radius = radius > QUAD_RADIUS_FLOOR ? std::fmin(radius, 4096.0f) : QUAD_RADIUS_FLOOR;
    float signed_radius = -radius;
    if (quad.indices[0] != source_index) {
        if (quad.indices[1] == source_index) {
            signed_radius = radius * -QUAD_CORNER_SCALE;
        } else if (quad.indices[2] == source_index) {
            signed_radius = radius;
        } else if (quad.indices[3] == source_index) {
            signed_radius = radius * QUAD_CORNER_SCALE;
        }
    }
    set_vector(value, center, signed_radius);
    return Outcome::pack_as_bytes;
}

template <Semantic semantic>
Outcome Context::compute_quad_frame() {
    VertexQuad quad;
    if (!mesh->find_vertex_quad(source_index, quad, position_transform)) {
        value = {};
        return Outcome::stored_directly;
    }
    VertexQuadFrame frame;
    frame.compute(source_index, quad);
    if constexpr (semantic == Semantic::quad_center_with_minor_length) {
        set_vector(value, quad.center, frame.minor_length);
    } else if constexpr (semantic == Semantic::quad_major_axis) {
        set_vector(value, frame.major_axis, frame.major_offset);
    } else if constexpr (semantic == Semantic::quad_minor_axis) {
        set_vector(value, frame.minor_axis, 0.0f);
    } else {
        auto const tangent = *mesh->tangent(source_index, scratch->tangent_cache);
        auto const bitangent = *mesh->binormal(source_index, scratch->tangent_cache);
        auto const& major = frame.major_axis;
        auto const& minor = frame.minor_axis;
        value = {
            tangent.z * major.z + (tangent.x * major.x + tangent.y * major.y),
            tangent.z * minor.z + (tangent.x * minor.x + tangent.y * minor.y),
            bitangent.z * major.z + (bitangent.x * major.x + bitangent.y * major.y),
            bitangent.z * minor.z + (bitangent.x * minor.x + bitangent.y * minor.y),
        };
    }
    return Outcome::stored_directly;
}

Outcome compute_conversion_position(Context& context) {
    auto const* const element = context.scratch->find_element(context.mesh, context.source_index);
    if (element == nullptr) {
        context.value = {0.0f, 0.0f, 0.0f, 1.0f};
        return Outcome::stored_directly;
    }
    auto position = element->position;
    if (context.position_transform != nullptr) {
        position = context.transformed_position(position);
    }
    set_vector(context.value, position, 1.0f);
    return Outcome::stored_directly;
}

Outcome Context::compute_conversion_plane() {
    auto const* const element = scratch->find_element(mesh, source_index);
    if (element == nullptr) {
        value = {};
        return Outcome::stored_directly;
    }
    auto const* record = element->records.data();
    auto const* const end = record + element->records.size();
    while (record != end && record->vertex_index != source_index) {
        ++record;
    }
    ASSERT(record != end);
    auto point = record->position;
    auto direction = element->normal;
    auto center = element->position;
    if (position_transform != nullptr) {
        point = transformed_position(point);
        center = transformed_position(center);
    }
    if (normal_transform != nullptr) {
        direction = normal_transform->rotate_vector(direction);
    }
    auto const delta_y = point.y - center.y;
    auto const delta_z = point.z - center.z;
    auto magnitude = direction;
    magnitude.x = std::fabs(magnitude.x);
    magnitude.y = std::fabs(magnitude.y);
    magnitude.z = std::fabs(magnitude.z);
    value = {};
    if (magnitude.x > magnitude.y && magnitude.x > magnitude.z) {
        value[0] = delta_y;
        value[1] = direction.x > 0.0f ? delta_z : -delta_z;
        return Outcome::stored_directly;
    }
    auto const delta_x = point.x - center.x;
    if (magnitude.y > magnitude.z) {
        value[0] = delta_z;
        value[1] = direction.y > 0.0f ? delta_x : -delta_x;
        return Outcome::stored_directly;
    }
    value[0] = direction.z > 0.0f ? delta_x : -delta_x;
    value[1] = delta_y;
    return Outcome::stored_directly;
}

Outcome Context::compute_skinning() {
    char const* failure = nullptr;
    VertexSkinning const* skinning = nullptr;
    if (mesh->skinning_weight_count == 0) {
        failure = bone_table == nullptr ? "No bone table" : "No weight map";
    } else if (bone_table == nullptr) {
        failure = "No bone table";
    } else if (mesh->skinning_weights.empty()) {
        failure = "No weight map";
    } else {
        skinning = mesh->skinning_weights.data() + static_cast<std::int64_t>(source_index);
    }
    value = {};
    if (skinning != nullptr) {
        auto const& table = *bone_table;
        for (std::size_t index = 0; index < skinning->influences.size(); ++index) {
            auto const& influence = skinning->influences[index];
            if (influence.bone < 0 || influence.weight == 0.0f) {
                return Outcome::pack_as_bytes;
            }
            auto const bone = static_cast<std::uint64_t>(influence.bone);
            if (table.size() <= bone) {
                failure = "Invalid bone table";
                break;
            }
            auto const mapped = table[bone];
            if (mapped < 0 || static_cast<std::uint64_t>(mapped) >= bone_limit) {
                failure = "Invalid bone table";
                break;
            }
            auto const weight = influence.weight;
            auto const limited = weight > 0.0f ? std::fmin(weight, 1.0f) : weight;
            auto const mapped_offset = static_cast<std::int32_t>(static_cast<std::uint32_t>(mapped) * 3u);
            value[index] = limited * 0.5f + static_cast<float>(mapped_offset);
        }
        if (failure == nullptr) {
            return Outcome::pack_as_bytes;
        }
    }
    log_leveled(LogLevel::warning, "%s\n", failure);
    value = {0.5f, 0.0f, 0.0f, 0.0f};
    return Outcome::pack_as_bytes;
}

Outcome compute_texture_attribute(Context& context, std::uint8_t semantic) {
    auto const kind = context.destination_is_bytes ? MeshAttributeType::packed_color : MeshAttributeType::float4;
    void* const destination = context.destination_is_bytes ? static_cast<void*>(context.bytes.data()) : static_cast<void*>(context.value.data());
    context.mesh->get_vertex_attribute(kind, semantic - static_cast<std::uint8_t>(Semantic::first_texture_attribute), context.source_index, destination);
    return Outcome::stored_directly;
}

}

template <typename Components>
void VertexElements::keep_unreplaced_components(Components& current, Components const& previous, VertexElementComponents components) {
    ASSERT(components <= VertexElementComponents::xyz);
    for (std::size_t component = 0; component < current.size(); ++component) {
        auto const replaced = components == VertexElementComponents::xyz ? component < 3 : component == static_cast<std::size_t>(components);
        if (!replaced) {
            current[component] = previous[component];
        }
    }
}

namespace {

Outcome Context::compute_semantic(std::uint8_t semantic) {
    switch (static_cast<Semantic>(semantic)) {
    case Semantic::zero:
        value = {};
        return Outcome::pack_as_bytes;
    case Semantic::position:
        return compute_position(*this);
    case Semantic::position_with_back_side:
        return compute_position_with_back_side(*this);
    case Semantic::color:
        return compute_color(*this);
    case Semantic::normal:
        return compute_normal(*this);
    case Semantic::first_texture_coordinate:
        return compute_texture_coordinate(0);
    case Semantic::second_texture_coordinate:
        return compute_texture_coordinate(1);
    case Semantic::tangent:
        return compute_tangent_vector<&MeshBase::tangent>();
    case Semantic::bitangent:
        return compute_tangent_vector<&MeshBase::binormal>();
    case Semantic::quad_center:
        return compute_quad_center();
    case Semantic::quad_center_with_minor_length:
        return compute_quad_frame<Semantic::quad_center_with_minor_length>();
    case Semantic::quad_major_axis:
        return compute_quad_frame<Semantic::quad_major_axis>();
    case Semantic::quad_minor_axis:
        return compute_quad_frame<Semantic::quad_minor_axis>();
    case Semantic::quad_tangent_factors:
        return compute_quad_frame<Semantic::quad_tangent_factors>();
    case Semantic::conversion_position:
        return compute_conversion_position(*this);
    case Semantic::conversion_plane:
        return compute_conversion_plane();
    case Semantic::skinning:
        return compute_skinning();
    default:
        return compute_texture_attribute(*this, semantic);
    }
}
}

void VertexElements::write_vertex_attributes(MeshBase* mesh, VertexConversionScratch* scratch, VertexBufferWriter const* writer, std::int32_t source_index,
                                             std::int32_t destination_index, Matrix4x3rm<float> const* position_transform,
                                             Matrix4x3rm<float> const* normal_transform, std::vector<std::int32_t> const* bone_table,
                                             std::size_t bone_limit) const {
    Context context = {
        .mesh = mesh,
        .scratch = scratch,
        .writer = writer,
        .source_index = source_index,
        .normal_transform = normal_transform,
        .position_transform = position_transform,
        .bone_table = bone_table,
        .bone_limit = bone_limit,
    };
    mesh->get_vertex(source_index, &context.vertex);
    for (std::size_t index = 0; index < element_count; ++index) {
        auto const& element = elements[index];
        context.value = {0.0f, 0.0f, 0.0f, 1.0f};
        context.bytes = DEFAULT_BYTES;
        std::uint8_t const semantic = element.semantic;
        ASSERT(semantic >= 1 && semantic <= 37);
        auto const array = static_cast<std::int32_t>(element.array);
        context.destination_is_bytes = writer->format.array_formats[static_cast<std::size_t>(array)] == VertexArrayFormat::four_normalized_bytes;
        auto const outcome = context.compute_semantic(semantic);
        if (outcome == Outcome::pack_as_bytes && context.destination_is_bytes) {
            pack_normalized_bytes(4, context.value.data(), context.bytes.data());
        }
        auto const components = element.components;
        if (element.broadcast) {
            if (context.destination_is_bytes) {
                std::fill(context.bytes.begin() + 1, context.bytes.end(), context.bytes[0]);
            } else {
                std::fill(context.value.begin() + 1, context.value.end(), context.value[0]);
            }
        }
        if (components == VertexElementComponents::all) {
            if (context.destination_is_bytes) {
                writer->write_bytes(array, destination_index, context.bytes.data());
            } else {
                writer->write_vector(array, destination_index, context.value.data());
            }
            continue;
        }
        if (context.destination_is_bytes) {
            Bytes previous = {};
            writer->read_bytes(array, destination_index, previous.data());
            keep_unreplaced_components(context.bytes, previous, components);
            writer->write_bytes(array, destination_index, context.bytes.data());
        } else {
            Value previous = {};
            writer->read_vector(array, destination_index, previous.data());
            keep_unreplaced_components(context.value, previous, components);
            writer->write_vector(array, destination_index, context.value.data());
        }
    }
}
}

