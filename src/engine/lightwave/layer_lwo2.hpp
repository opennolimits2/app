#pragma once

#include "engine/lightwave/lightwave_object.hpp"
#include "engine/lightwave/point_list_lwo2.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct File;
struct Material;
struct MeshBase;
}

namespace engine::lightwave {
struct Object_LWO2;
struct Surface_LWO2;

struct Layer_LWO2 {
    std::vector<std::unique_ptr<PointList_LWO2>> point_lists;
    std::vector<std::unique_ptr<PolygonList_LWO2>> polygon_lists;
    std::string name;
    Vector3<float> pivot;
    std::uint16_t number = 0;
    std::uint16_t parent = 0xffff;

    PointList_LWO2* add_point_list();
    PolygonList_LWO2* add_polygon_list(PointList_LWO2* points);
    void set_name(std::string const& layer_name);
    void export_mesh_faces(PointList_LWO2* points, MeshBase* mesh, std::map<Material*, Surface_LWO2*> const& material_surfaces);
    void write_layer(File& file, Object_LWO2* object, std::map<Surface_LWO2*, std::int32_t> const& surface_indices, std::int32_t layer_index);

    Layer_LWO2() = default;
    Layer_LWO2(Layer_LWO2 const&) = delete;
    Layer_LWO2& operator=(Layer_LWO2 const&) = delete;
    ~Layer_LWO2();
};
}
