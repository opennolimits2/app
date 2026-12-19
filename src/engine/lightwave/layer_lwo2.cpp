#include "engine/lightwave/layer_lwo2.hpp"

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/lightwave/lightwave_export.hpp"
#include "engine/lightwave/lightwave_object.hpp"
#include "engine/lightwave/lightwave_scene.hpp"
#include "engine/lightwave/point_list_lwo2.hpp"
#include "engine/lightwave/polygon_lwo2.hpp"
#include "engine/lightwave/surface_lwo2.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/standard_mesh.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::int32_t TRIANGLE_VERTEX_COUNT = 3;
}

void lightwave::Layer_LWO2::export_mesh_faces(PointList_LWO2* points, MeshBase* mesh, std::map<Material*, Surface_LWO2*> const& material_surfaces) {
    auto* const polygons = add_polygon_list(points);
    auto* const first_container = mesh->node_container();
    auto const face_count = first_container->face_count();
    for (std::int32_t index = 0; index < face_count; ++index) {
        auto* const container = mesh->node_container();
        auto* const face = container->face(index);
        auto polygon = lightwave::Polygon_LWO2::create(TRIANGLE_VERTEX_COUNT);
        auto* const vertices = polygon->vertices.data();
        vertices[0] = static_cast<std::uint32_t>(face->vertices[2]);
        vertices[1] = static_cast<std::uint32_t>(face->vertices[1]);
        vertices[2] = static_cast<std::uint32_t>(face->vertices[0]);
        if (!material_surfaces.empty()) {
            auto const found = material_surfaces.find(static_cast<Material*>(face->material.get()));
            if (found != material_surfaces.end()) {
                polygon->surface = found->second;
            }
        }
        polygons->polygons.push_back(std::move(polygon));
    }
}
}

namespace engine::lightwave {
PointList_LWO2* Layer_LWO2::add_point_list() {
    point_lists.push_back(std::make_unique<PointList_LWO2>());
    return point_lists.back().get();
}

PolygonList_LWO2* Layer_LWO2::add_polygon_list(PointList_LWO2* points) {
    polygon_lists.push_back(std::make_unique<PolygonList_LWO2>(PolygonList_LWO2{.polygons = {}, .points = points}));
    return polygon_lists.back().get();
}

void Layer_LWO2::set_name(std::string const& layer_name) {
    name = layer_name;
}

Layer_LWO2::~Layer_LWO2() {
    polygon_lists.clear();
    point_lists.clear();
}
}
