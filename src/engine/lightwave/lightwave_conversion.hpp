#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/lightwave/object_lwo2.hpp"
#include "engine/lightwave/polygon_lwo2.hpp"
#include "engine/lightwave/lightwave_object.hpp"
#include "engine/matrix.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct JobState;
}

namespace engine::lightwave {
enum class TextureProjection {
    none,
    planar_x,
    planar_y,
    planar_z,
    cylindrical_x,
    cylindrical_y,
    cylindrical_z,
    cubic,
    spherical_x,
    spherical_y,
    spherical_z,
    uv_map,
};

struct OwnedReference {
    IntrusivePointer<RefObject> pointer;
};

struct TextureLayer {
    std::string uv_map;
    TextureProjection projection;
    Vector3<float> center;
    Vector3<float> size;
    Vector3<float> rotation;
    float wrap_width;
    float wrap_height;
};

struct SurfaceConversion_LWO2 {
    OwnedReference reference;
    Object_LWO2 const* object;
    std::string uv_map;
    TextureProjection projection;
    Vector3<float> center;
    Vector3<float> size;
    Vector3<float> rotation;
    float wrap_width;
    float wrap_height;
    std::array<TextureLayer, 7> further_layers;
    std::string rgb_map;
    std::string rgba_map;
    float vertex_color_intensity;

    SurfaceConversion_LWO2() = default;

    void reset(Object_LWO2 const* source_object);
    void vertex_colors(PolygonList_LWO2 const* polygons, Polygon_LWO2 const* polygon, std::array<std::int32_t, 3> const* point_indices,
                       std::array<PackedColor, 3>* colors) const;
    void triangle_uvs(char const* uv_map, PolygonList_LWO2 const* polygons, std::int32_t polygon_index,
                      std::array<std::int32_t, 3> const* point_indices, std::array<Vector2<float>, 3>* uvs) const;
    void texture_coordinates(PolygonList_LWO2 const* polygons, std::int32_t polygon_index, std::array<std::int32_t, 3> const* point_indices,
                             std::array<Vector2<float>, 3>* uvs, std::array<Vector2<float>, 3>* second_uvs) const;

    Vector2<float> planar_uv(TextureProjection axis, Vector3<float> const& local) const;
    void planar_uvs(TextureProjection axis, Matrix4x3rm<float> const& transform, PolygonList_LWO2 const* polygons,
                    std::array<std::int32_t, 3> const* point_indices, std::array<Vector2<float>, 3>* uvs) const;
    void cubic_uvs(Matrix4x3rm<float> const& transform, PolygonList_LWO2 const* polygons, std::array<std::int32_t, 3> const* point_indices,
                   std::array<Vector2<float>, 3>* uvs) const;
    void cylindrical_uvs(TextureProjection axis, PolygonList_LWO2 const* polygons, std::array<std::int32_t, 3> const* point_indices,
                         std::array<Vector2<float>, 3>* uvs) const;
    void spherical_uvs(TextureProjection axis, PolygonList_LWO2 const* polygons, std::array<std::int32_t, 3> const* point_indices,
                       std::array<Vector2<float>, 3>* uvs) const;
    std::string const* primary_uv_map_name(PolygonList_LWO2 const* polygons) const;
    void secondary_triangle_uvs(std::string const& primary, PolygonList_LWO2 const* polygons, std::int32_t polygon_index,
                                std::array<std::int32_t, 3> const* point_indices, std::array<Vector2<float>, 3>* second_uvs) const;

private:
    static bool lift_angle(double& angle, double reference);
    static double wrapped_angle(float angle, double offset, float wrap);
    static bool is_valid_point(std::int32_t index, std::int32_t count);
    template <typename Map, typename Visit>
    static bool visit_maps(std::vector<std::unique_ptr<Map>> const& maps, Visit&& visit);
    static void unwrap_triangle_angles(std::array<double, 3>* angles);
};

void resolve_clip_path(JobState& job, std::string const& file, FilePath& path);
}
