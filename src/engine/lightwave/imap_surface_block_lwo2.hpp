#pragma once

#include "engine/lightwave/lightwave_object.hpp"
#include "engine/lightwave/surface_block_lwo2.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine::lightwave {
struct IMAPSurfaceBlock_LWO2 : SurfaceBlock_LWO2 {
    std::int32_t image = 0;
    ImageProjection_LWO2 projection = ImageProjection_LWO2::planar;
    std::string uv_map;
    Vector3<float> center;
    Vector3<float> size;
    Vector3<float> rotation;
    float wrap_width = 0;
    float wrap_height = 0;
    ProjectionAxis_LWO2 axis = ProjectionAxis_LWO2::x;

    char const* uv_map_name() const;
    void copy_mapping(std::string& target_uv_map, TextureProjection& target_projection, Vector3<float>& target_center, Vector3<float>& target_size,
                      Vector3<float>& target_rotation, float& target_wrap_width, float& target_wrap_height) const;

    static std::unique_ptr<IMAPSurfaceBlock_LWO2> create(std::string const& ordinal, bool enabled, OpacityType_LWO2 opacity_type, std::int32_t image,
                                         ImageProjection_LWO2 projection, ProjectionAxis_LWO2 axis, Vector3<float> const& center, Vector3<float> const& size,
                                         Vector3<float> const& rotation, std::string const& uv_map, float opacity, float wrap_width,
                                         float wrap_height);

private:
    static void keep_size_away_from_zero(float& value);
    static TextureProjection axis_projection(ProjectionAxis_LWO2 axis, TextureProjection x, TextureProjection y, TextureProjection z);
};
}
