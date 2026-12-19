#pragma once

#include "engine/lightwave/point_list_lwo2.hpp"
#include "engine/lightwave/polygon_lwo2.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <typeinfo>
#include <vector>

namespace engine {

struct File;
struct FilePath;
struct JobState;
struct Material;
struct MeshBase;
struct Model;
template <typename Object>
class IntrusivePointer;
enum class LightWaveExportFlag;

}

namespace engine::lightwave {
enum class TextureProjection;
struct Object_LWO2;
struct Polygon_LWO2;
struct Surface_LWO2;
struct SurfaceConversion_LWO2;

struct PolygonList_LWO2 {
    std::vector<std::unique_ptr<Polygon_LWO2>> polygons;
    PointList_LWO2* points = nullptr;
};

enum class ImageProjection_LWO2 {
    planar = 0,
    cylindrical = 1,
    spherical = 2,
    cubic = 3,
    front = 4,
    uv = 5,
};

enum class ProjectionAxis_LWO2 {
    x = 0,
    y = 1,
    z = 2,
};

struct UVValue_LWO2 {
    float u = 0;
    float v = 0;
    bool assigned = false;
};

struct UVMap_LWO2 {
    std::string name;
    std::vector<UVValue_LWO2> values;
    PointList_LWO2* points = nullptr;
    std::int32_t count = 0;
};

struct DiscontinuousUVValue_LWO2 {
    std::int32_t polygon = 0;
    std::int32_t point = 0;
    float u = 0;
    float v = 0;
};

struct RGBValue_LWO2 {
    float red = 1;
    float green = 1;
    float blue = 1;
    bool assigned = false;
};

struct RGBMap_LWO2 {
    std::string name;
    PointList_LWO2* points = nullptr;
    std::vector<RGBValue_LWO2> values;
    std::int32_t count = 0;
};

struct RGBAValue_LWO2 {
    float red = 1;
    float green = 1;
    float blue = 1;
    float alpha = 1;
    bool assigned = false;
};

struct RGBAMap_LWO2 {
    std::string name;
    PointList_LWO2* points = nullptr;
    std::vector<RGBAValue_LWO2> values;
    std::int32_t count = 0;
};

struct WeightMap_LWO2 {
    std::string name;
    PointList_LWO2* points = nullptr;
    std::vector<float> values;
    std::int32_t count = 0;
};

struct Clip_LWO2 {
    virtual ~Clip_LWO2() = default;

    std::int32_t index = 0;
    bool is_still = false;
};

}
