#include "engine/lightwave/imap_surface_block_lwo2.hpp"

#include "engine/lightwave/lightwave_conversion.hpp"
#include "engine/lightwave/lightwave_object.hpp"
#include "engine/lightwave/surface_block_lwo2.hpp"
#include "engine/scalar_math.hpp"

#include <cmath>
#include <cstdint>
#include <memory>
#include <string>

namespace engine::lightwave {
namespace {
constexpr float SMALLEST_TEXTURE_SIZE = 0x1p-22f;
}

void IMAPSurfaceBlock_LWO2::keep_size_away_from_zero(float& value) {
    if (std::fabs(value) < SMALLEST_TEXTURE_SIZE) {
        value = value < 0.0f ? -SMALLEST_TEXTURE_SIZE : SMALLEST_TEXTURE_SIZE;
    }
}

TextureProjection IMAPSurfaceBlock_LWO2::axis_projection(ProjectionAxis_LWO2 axis, TextureProjection x, TextureProjection y, TextureProjection z) {
    if (axis == ProjectionAxis_LWO2::z) {
        return z;
    }
    return axis == ProjectionAxis_LWO2::y ? y : x;
}

void IMAPSurfaceBlock_LWO2::copy_mapping(std::string& target_uv_map, TextureProjection& target_projection, Vector3<float>& target_center,
                                         Vector3<float>& target_size, Vector3<float>& target_rotation, float& target_wrap_width,
                                         float& target_wrap_height) const {
    target_size = size;
    keep_size_away_from_zero(target_size.x);
    keep_size_away_from_zero(target_size.y);
    keep_size_away_from_zero(target_size.z);
    target_center = center;
    target_rotation = rotation;
    target_wrap_width = wrap_width;
    target_wrap_height = wrap_height;
    switch (projection) {
    case ImageProjection_LWO2::planar:
        target_projection = axis_projection(axis, TextureProjection::planar_x, TextureProjection::planar_y, TextureProjection::planar_z);
        return;
    case ImageProjection_LWO2::cylindrical:
        target_projection = axis_projection(axis, TextureProjection::cylindrical_x, TextureProjection::cylindrical_y, TextureProjection::cylindrical_z);
        return;
    case ImageProjection_LWO2::spherical:
        target_projection = axis_projection(axis, TextureProjection::spherical_x, TextureProjection::spherical_y, TextureProjection::spherical_z);
        return;
    case ImageProjection_LWO2::cubic:
        target_projection = TextureProjection::cubic;
        return;
    case ImageProjection_LWO2::front:
        target_projection = TextureProjection::planar_z;
        return;
    case ImageProjection_LWO2::uv:
        target_uv_map.assign(uv_map_name());
        if (!target_uv_map.empty()) {
            target_projection = TextureProjection::uv_map;
        }
        return;
    default:
        return;
    }
}

std::unique_ptr<IMAPSurfaceBlock_LWO2> IMAPSurfaceBlock_LWO2::create(std::string const& ordinal, bool enabled, OpacityType_LWO2 opacity_type, std::int32_t image,
                                                     ImageProjection_LWO2 projection, ProjectionAxis_LWO2 axis, Vector3<float> const& center,
                                                     Vector3<float> const& size, Vector3<float> const& rotation, std::string const& uv_map,
                                                     float opacity, float wrap_width, float wrap_height) {
    auto block = std::make_unique<IMAPSurfaceBlock_LWO2>();
    block->ordinal = ordinal;
    block->opacity = opacity;
    block->opacity_type = opacity_type;
    block->enabled = enabled;
    block->is_image_map = true;
    block->image = image;
    block->projection = projection;
    block->uv_map = uv_map;
    block->center = center;
    block->size = size;
    block->rotation = rotation;
    block->wrap_width = wrap_width;
    block->wrap_height = wrap_height;
    block->axis = axis;
    return block;
}

char const* IMAPSurfaceBlock_LWO2::uv_map_name() const {
    return uv_map.c_str();
}
}
