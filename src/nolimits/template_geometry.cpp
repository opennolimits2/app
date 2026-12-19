#include "nolimits/creation_mesh_template.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/matrix3x3.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/value_noise.hpp"
#include "engine/vertex.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/final_render_model_materials.hpp"
#include "nolimits/template_corner_access.hpp"
#include "nolimits/template_polygon.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace nolimits {

namespace {

constexpr std::uint32_t double_sided_material_flag = 0x80000;
constexpr std::size_t MAXIMUM_VERTEX_TOTAL = 0x7ffffffe;
constexpr float NORMAL_LENGTH_THRESHOLD = 0x1p-22f;

struct LongerNormalFirst {
    static float squared_length(engine::Vector3<float> const& vector) {
        auto const squared_y = vector.y * vector.y;
        return vector.z * vector.z + (vector.x * vector.x + squared_y);
    }

    bool operator()(engine::Vector3<float> const& left, engine::Vector3<float> const& right) const {
        return squared_length(left) > squared_length(right);
    }
};

struct TextureOffset {
    float u = 0;
    float v = 0;
    bool mirrored = false;
};

struct PolygonMapping {
    bool degenerate = true;
    engine::Matrix3x3<float> basis;
};

TextureOffset texture_offset_at(bool randomizes, engine::Vector3<float> const* position) {
    if (!randomizes) {
        return {};
    }
    auto const x = static_cast<std::int32_t>(std::floor(position->x));
    auto const y = static_cast<std::int32_t>(std::floor(position->y));
    auto const z = static_cast<std::int32_t>(std::floor(position->z));
    auto const first = engine::value_noise_lattice(x, y, z);
    auto const second = engine::value_noise_lattice(y, z, x);
    auto const third = engine::value_noise_lattice(z, x, y);
    return {.u = first * 0.5f + 0.5f, .v = second * 0.5f + 0.5f, .mirrored = third >= 0.0f};
}

void add_material(std::vector<engine::IntrusivePointer<engine::Material>>& materials, engine::RefObject* material) {
    auto* const typed = static_cast<engine::Material*>(material);
    auto const found = std::find_if(materials.begin(), materials.end(), [typed](auto const& slot) { return slot.get() == typed; });
    if (found != materials.end()) {
        return;
    }
    materials.push_back(engine::IntrusivePointer<engine::Material>::retained(typed));
}

bool is_automatic_material(engine::RefObject* material) {
    auto const* const typed = static_cast<engine::Material const*>(material);
    if ((typed->flags & double_sided_material_flag) != 0) {
        return true;
    }
    return is_automatic_material_name(typed->name);
}

engine::Vector3<float> face_normal_sum(std::vector<engine::Vector3<float>>& normals, std::vector<std::int32_t> const& corners, engine::MeshBase* mesh) {
    auto const triangles = corners.size() / 3;
    normals.clear();
    normals.reserve(triangles);
    for (std::size_t triangle = 0; triangle != triangles; ++triangle) {
        auto const first_index = template_corner_at(corners, triangle * 3);
        auto const second_index = template_corner_at(corners, triangle * 3 + 1);
        auto const third_index = template_corner_at(corners, triangle * 3 + 2);
        std::array<engine::Vector3<float>, 3> points;
        mesh->get_vertex_position(first_index, &points[0]);
        mesh->get_vertex_position(second_index, &points[1]);
        mesh->get_vertex_position(third_index, &points[2]);
        auto const from_third = points[1] - points[2];
        auto const from_first = points[1] - points[0];
        engine::Vector3<float> normal;
        engine::cross_dispatched(from_third, from_first, normal);
        normals.push_back(normal);
    }
    std::sort(normals.begin(), normals.end(), LongerNormalFirst{});
    if (normals.empty()) {
        return {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    }
    engine::Vector3<float> sum = {.x = normals[0].x + 0.0f, .y = normals[0].y + 0.0f, .z = normals[0].z + 0.0f};
    for (std::size_t index = 1; index != normals.size(); ++index) {
        auto const& normal = normals[index];
        auto const length = std::sqrt(LongerNormalFirst::squared_length(sum));
        engine::Vector3<float> direction = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
        if (!(length < NORMAL_LENGTH_THRESHOLD)) {
            auto const scale = 1.0f / length;
            direction = {.x = sum.x * scale, .y = sum.y * scale, .z = sum.z * scale};
        }
        auto const projected_y = direction.y * normal.y;
        auto const alignment = direction.z * normal.z + (direction.x * normal.x + projected_y);
        if (alignment < -0.2f) {
            sum = {.x = sum.x - normal.x, .y = sum.y - normal.y, .z = sum.z - normal.z};
        } else {
            sum = {.x = normal.x + sum.x, .y = normal.y + sum.y, .z = normal.z + sum.z};
        }
    }
    return sum;
}

PolygonMapping polygon_mapping(std::vector<engine::Vector3<float>>& normals, std::vector<std::int32_t> const& corners, engine::MeshBase* mesh,
                               bool alternative_texture_axis) {
    PolygonMapping mapping;
    mapping.basis.set_identity();
    auto sum = face_normal_sum(normals, corners, mesh);
    auto const length = std::sqrt(LongerNormalFirst::squared_length(sum));
    if (length < NORMAL_LENGTH_THRESHOLD) {
        return mapping;
    }
    auto const scale = 1.0f / length;
    sum = {.x = sum.x * scale, .y = sum.y * scale, .z = sum.z * scale};
    if (length != 0.0f) {
        mapping.basis = texture_basis(sum, alternative_texture_axis);
        mapping.degenerate = false;
    }
    return mapping;
}

engine::Vector3<float> scaled_position(engine::Vertex const& vertex, engine::Vector3<float> const* scale) {
    return {.x = vertex.position.x * scale->x, .y = vertex.position.y * scale->y, .z = vertex.position.z * scale->z};
}

engine::Matrix3x3<float> dominant_axis_basis(engine::Vector3<float> const& normal) {
    engine::Matrix3x3<float> axes;
    axes.set_identity();
    auto const x = std::fabs(normal.x);
    auto const y = std::fabs(normal.y);
    auto const z = std::fabs(normal.z);
    axes.columns[2].z = 0.0f;
    if (x > y && x > z) {
        axes.columns[0].x = 0.0f;
        axes.columns[2].x = -1.0f;
    } else if (y > x && y > z) {
        axes.columns[1].y = 0.0f;
        axes.columns[2].y = -1.0f;
    }
    return axes;
}

void apply_texture_mapping(engine::Vertex& vertex, PolygonMapping const& mapping, engine::Vector3<float> const& face_normal,
                           engine::Vector3<float> const* scale, TextureOffset const& offset) {
    engine::Vector3<float> mapped;
    if (!mapping.degenerate) {
        mapped = mapping.basis * scaled_position(vertex, scale);
    } else {
        auto const axes = dominant_axis_basis(face_normal);
        mapped = axes * scaled_position(vertex, scale);
    }
    engine::Vector2<float> coordinate = {.x = offset.u + mapped.x, .y = offset.v + mapped.y};
    vertex.texture_coordinates[0] = coordinate;
    if (offset.mirrored) {
        vertex.texture_coordinates[0].x = -coordinate.x;
    }
}

std::int32_t vertex_index(std::map<engine::Vertex, std::int32_t>& lookup, std::vector<engine::Vertex>& vertices, engine::Vertex const& candidate) {
    auto const found = lookup.find(candidate);
    if (found != lookup.end()) {
        return found->second;
    }
    auto const index = static_cast<std::int32_t>(vertices.size());
    vertices.push_back(candidate);
    lookup.try_emplace(candidate, index);
    return index;
}

void add_polygon_faces(TemplatePolygon const& polygon, engine::MeshBase* mesh, std::vector<engine::Vertex>& vertices,
                       std::vector<engine::StandardFace>& faces, std::map<engine::Vertex, std::int32_t>& lookup, bool automatic,
                       PolygonMapping const& mapping, engine::Vector3<float> const* scale, TextureOffset const& offset) {
    auto const& corners = polygon.corners;
    auto const triangles = corners.size() / 3;
    faces.reserve(faces.size() + triangles);
    for (std::size_t triangle = 0; triangle != triangles; ++triangle) {
        engine::StandardFace face;
        std::array<std::int32_t, 3> indices;
        indices[0] = template_corner_at(corners, triangle * 3);
        indices[1] = template_corner_at(corners, triangle * 3 + 1);
        indices[2] = template_corner_at(corners, triangle * 3 + 2);
        engine::Vector3<float> face_normal;
        if (mapping.degenerate && automatic) {
            std::array<engine::Vector3<float>, 3> points;
            mesh->get_vertex_position(indices[0], &points[0]);
            mesh->get_vertex_position(indices[1], &points[1]);
            mesh->get_vertex_position(indices[2], &points[2]);
            engine::triangle_normal(points[0], points[1], points[2], face_normal);
        }
        face.material = polygon.material;
        for (std::size_t corner = 0; corner != indices.size(); ++corner) {
            engine::Vertex candidate;
            mesh->get_vertex(indices[corner], &candidate);
            if (automatic) {
                apply_texture_mapping(candidate, mapping, face_normal, scale, offset);
            }
            face.vertices[corner] = vertex_index(lookup, vertices, candidate);
        }
        faces.push_back(face);
    }
}

}

void build_template_geometry(TemplatePolygons* polygons, engine::MeshBase* mesh, std::vector<engine::Vertex>* vertices,
                             std::vector<engine::StandardFace>* faces, std::vector<engine::IntrusivePointer<engine::Material>>* materials,
                             TextureMappingOptions const& options) {
    std::map<engine::Vertex, std::int32_t> lookup;
    std::vector<engine::Vector3<float>> normals;
    auto const vertex_total = vertices->size();
    ASSERT(vertex_total <= MAXIMUM_VERTEX_TOTAL);
    for (std::size_t index = 0; index != vertex_total; ++index) {
        lookup.try_emplace((*vertices)[index], static_cast<std::int32_t>(index));
    }
    auto const offset = texture_offset_at(options.randomizes_offset, &options.offset_position);
    for (auto const& polygon : *polygons) {
        auto* const material = polygon->material.get();
        auto automatic = false;
        if (material != nullptr) {
            add_material(*materials, material);
            automatic = is_automatic_material(material);
        }
        PolygonMapping mapping = {.degenerate = false};
        if (automatic) {
            mapping = polygon_mapping(normals, polygon->corners, mesh, options.alternative_axis);
        }
        add_polygon_faces(*polygon, mesh, *vertices, *faces, lookup, automatic, mapping, &options.scale, offset);
    }
}

}
