#pragma once

#include "engine/lightwave/discontinuous_uv_map_lwo2.hpp"
#include "engine/lightwave/layer_lwo2.hpp"
#include "engine/lightwave/lightwave_object.hpp"
#include "engine/lightwave/point_list_lwo2.hpp"
#include "engine/lightwave/still_clip_lwo2.hpp"
#include "engine/lightwave/surface_lwo2.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct File;
struct FilePath;
struct JobState;
struct MeshBase;
struct Model;

template <typename Object>
class IntrusivePointer;
}

namespace engine::lightwave {
struct Object_LWO2;
struct Surface_LWO2;

struct Object_LWO2 {
    std::int32_t layer_count = 0;
    std::vector<std::unique_ptr<Layer_LWO2>> layers;
    std::vector<std::unique_ptr<Surface_LWO2>> surfaces;
    std::vector<std::unique_ptr<UVMap_LWO2>> uv_maps;
    std::vector<std::unique_ptr<DiscontinuousUVMap_LWO2>> discontinuous_uv_maps;
    std::vector<std::unique_ptr<RGBMap_LWO2>> rgb_maps;
    std::vector<std::unique_ptr<RGBAMap_LWO2>> rgba_maps;
    std::vector<std::unique_ptr<WeightMap_LWO2>> weight_maps;
    std::vector<std::unique_ptr<Clip_LWO2>> clips;

    Object_LWO2() = default;
    Object_LWO2(Object_LWO2 const&) = delete;
    Object_LWO2& operator=(Object_LWO2 const&) = delete;
    ~Object_LWO2();

    Layer_LWO2* layer(std::uint16_t number);
    Layer_LWO2* layer_at(std::uint32_t index);
    Surface_LWO2* surface(std::string const& name, bool create);
    UVMap_LWO2* add_uv_map(PointList_LWO2* points, std::string const& name);
    DiscontinuousUVMap_LWO2* add_discontinuous_uv_map(PolygonList_LWO2* polygons, std::string const& name);
    RGBMap_LWO2* add_rgb_map(PointList_LWO2* points, std::string const& name);
    RGBAMap_LWO2* add_rgba_map(PointList_LWO2* points, std::string const& name);
    WeightMap_LWO2* add_weight_map(PointList_LWO2* points, std::string const& name);

    Clip_LWO2* find_clip(std::int32_t index) const;
    StillClip_LWO2 const* still_clip_with_file(std::int32_t image) const;
    IntrusivePointer<Model> convert(JobState& job, FilePath const& directory, std::int32_t layer_selector, std::uint8_t first, std::uint8_t second,
                                    bool mark_back_sides, float scale);
    std::int32_t find_or_add_still_clip(std::string const& file_name, bool create);
    void export_mesh_vertices(PointList_LWO2* points, MeshBase* mesh, LightWaveExportFlag flags);
    void write_clips(File& file);
    UVMap_LWO2* find_uv_map(char const* name, PointList_LWO2 const* points) const;
    DiscontinuousUVMap_LWO2* find_discontinuous_uv_map(char const* name, PolygonList_LWO2 const* polygons) const;
    RGBMap_LWO2* find_rgb_map(char const* name, PointList_LWO2 const* points) const;
    RGBAMap_LWO2* find_rgba_map(char const* name, PointList_LWO2 const* points) const;
};
}
