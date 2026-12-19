#include "engine/lightwave/lightwave_conversion.hpp"

#include "engine/allege.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/lightwave/lightwave_object.hpp"
#include "engine/lightwave/object_lwo2.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/unicode.hpp"
#include "engine/utf8_encoding.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::lightwave {

namespace {

constexpr float HALF = 0.5f;

}

bool SurfaceConversion_LWO2::lift_angle(double& angle, double reference) {
    if (angle < reference && reference - angle >= engine::radians(180.0)) {
        do {
            angle += engine::radians(360.0);
        } while (angle < reference);
        return true;
    }
    return false;
}

double SurfaceConversion_LWO2::wrapped_angle(float angle, double offset, float wrap) {
    return (static_cast<double>(angle) + offset) * static_cast<double>(wrap);
}

bool SurfaceConversion_LWO2::is_valid_point(std::int32_t index, std::int32_t count) {
    return index >= 0 && index < count;
}

template <typename Map, typename Visit>
bool SurfaceConversion_LWO2::visit_maps(std::vector<std::unique_ptr<Map>> const& maps, Visit&& visit) {
    auto const size = maps.size();
    auto const count = static_cast<std::int32_t>(size);
    if (count < 1) {
        return false;
    }
    for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
        ASSERT(index != size);
        if (visit(maps[index].get())) {
            return true;
        }
    }
    return false;
}

void SurfaceConversion_LWO2::unwrap_triangle_angles(std::array<double, 3>* angles) {
    auto& values = *angles;
    if (lift_angle(values[0], values[1]) || lift_angle(values[0], values[2])) {
        if (!lift_angle(values[1], values[2])) {
            lift_angle(values[2], values[1]);
        }
        return;
    }
    if (lift_angle(values[1], values[2]) || lift_angle(values[1], values[0])) {
        lift_angle(values[2], values[0]);
        return;
    }
    if (!lift_angle(values[2], values[0])) {
        lift_angle(values[2], values[1]);
    }
}

Vector2<float> SurfaceConversion_LWO2::planar_uv(TextureProjection axis, Vector3<float> const& local) const {
    if (axis == TextureProjection::planar_x) {
        return {.x = local.z / size.z + HALF, .y = local.y / size.y + HALF};
    }
    if (axis == TextureProjection::planar_y) {
        return {.x = local.x / size.x + HALF, .y = local.z / size.z + HALF};
    }
    return {.x = local.x / size.x + HALF, .y = local.y / size.y + HALF};
}

void SurfaceConversion_LWO2::planar_uvs(TextureProjection axis, Matrix4x3rm<float> const& transform, PolygonList_LWO2 const* polygons,
                                        std::array<std::int32_t, 3> const* point_indices, std::array<Vector2<float>, 3>* uvs) const {
    auto const* points = polygons->points;
    auto const count = points->count;
    for (std::size_t corner = 0; corner < 3; ++corner) {
        auto const index = (*point_indices)[corner];
        if (!is_valid_point(index, count)) {
            continue;
        }
        Vector3<float> local;
        transform_point_matrix4x3rm_dispatched(transform, points->points[index], local);
        (*uvs)[corner] = planar_uv(axis, local);
    }
}

void SurfaceConversion_LWO2::cubic_uvs(Matrix4x3rm<float> const& transform, PolygonList_LWO2 const* polygons,
                                       std::array<std::int32_t, 3> const* point_indices, std::array<Vector2<float>, 3>* uvs) const {
    auto const* points = polygons->points;
    auto const count = points->count;
    auto const& indices = *point_indices;
    if (!is_valid_point(indices[0], count) || !is_valid_point(indices[1], count) || !is_valid_point(indices[2], count)) {
        return;
    }
    Plane<float> plane;
    plane.set_from_points(points->points[indices[0]], points->points[indices[1]], points->points[indices[2]], true);
    auto const along_x = std::fabs(plane.normal.x);
    auto const along_y = std::fabs(plane.normal.y);
    auto const along_z = std::fabs(plane.normal.z);
    if (along_x >= along_y && along_x >= along_z) {
        planar_uvs(TextureProjection::planar_x, transform, polygons, point_indices, uvs);
        return;
    }
    if (along_y >= along_z) {
        planar_uvs(TextureProjection::planar_y, transform, polygons, point_indices, uvs);
        return;
    }
    planar_uvs(TextureProjection::planar_z, transform, polygons, point_indices, uvs);
}

void SurfaceConversion_LWO2::cylindrical_uvs(TextureProjection axis, PolygonList_LWO2 const* polygons,
                                             std::array<std::int32_t, 3> const* point_indices, std::array<Vector2<float>, 3>* uvs) const {
    auto const* points = polygons->points;
    auto const count = points->count;
    std::array<double, 3> angles = {};
    for (std::size_t corner = 0; corner < 3; ++corner) {
        auto const index = (*point_indices)[corner];
        if (!is_valid_point(index, count)) {
            angles[corner] = 0;
            (*uvs)[corner].y = 0;
            continue;
        }
        auto const& point = points->points[index];
        if (axis == TextureProjection::cylindrical_x) {
            angles[corner] = wrapped_angle(std::atan2(point.y - center.y, point.z - center.z), engine::radians(90.0), wrap_width);
            (*uvs)[corner].y = (point.x - center.x) / size.x + HALF;
        } else if (axis == TextureProjection::cylindrical_y) {
            angles[corner] = wrapped_angle(std::atan2(point.z - center.z, point.x - center.x), -engine::radians(90.0), wrap_width);
            (*uvs)[corner].y = (point.y - center.y) / size.y + HALF;
        } else {
            angles[corner] = wrapped_angle(std::atan2(-(point.y - center.y), point.x - center.x), -engine::radians(90.0), wrap_width);
            (*uvs)[corner].y = (point.z - center.z) / size.z + HALF;
        }
    }
    unwrap_triangle_angles(&angles);
    for (std::size_t corner = 0; corner < 3; ++corner) {
        (*uvs)[corner].x = static_cast<float>(angles[corner] / engine::radians(360.0));
    }
}

void SurfaceConversion_LWO2::spherical_uvs(TextureProjection axis, PolygonList_LWO2 const* polygons,
                                           std::array<std::int32_t, 3> const* point_indices, std::array<Vector2<float>, 3>* uvs) const {
    auto const* points = polygons->points;
    auto const count = points->count;
    std::array<double, 3> longitudes = {};
    std::array<double, 3> latitudes = {};
    for (std::size_t corner = 0; corner < 3; ++corner) {
        auto const index = (*point_indices)[corner];
        if (!is_valid_point(index, count)) {
            longitudes[corner] = 0;
            latitudes[corner] = 0;
            continue;
        }
        auto const& point = points->points[index];
        if (axis == TextureProjection::spherical_x) {
            longitudes[corner] = wrapped_angle(std::atan2(point.y, point.z), engine::radians(90.0), wrap_width);
            latitudes[corner] = wrapped_angle(std::atan2(point.z, point.x), -engine::radians(90.0), wrap_height);
        } else if (axis == TextureProjection::spherical_y) {
            longitudes[corner] = wrapped_angle(std::atan2(-point.y, point.x), -engine::radians(90.0), wrap_width);
            latitudes[corner] = wrapped_angle(std::atan2(point.z, point.y), -engine::radians(90.0), wrap_height);
        } else {
            longitudes[corner] = wrapped_angle(std::atan2(point.z, point.x), -engine::radians(90.0), wrap_width);
            latitudes[corner] = wrapped_angle(std::atan2(point.z, point.y), -engine::radians(90.0), wrap_height);
        }
    }
    unwrap_triangle_angles(&longitudes);
    unwrap_triangle_angles(&latitudes);
    for (std::size_t corner = 0; corner < 3; ++corner) {
        (*uvs)[corner] = {.x = static_cast<float>(longitudes[corner] / engine::radians(360.0)), .y = static_cast<float>(latitudes[corner] / engine::radians(360.0))};
    }
}

std::string const* SurfaceConversion_LWO2::primary_uv_map_name(PolygonList_LWO2 const* polygons) const {
    auto const* points = polygons->points;
    std::string const* name = nullptr;
    auto const found = visit_maps(object->uv_maps, [&](UVMap_LWO2 const* map) {
        if (map->points != points) {
            return false;
        }
        name = &map->name;
        return true;
    });
    if (found) {
        return name;
    }
    visit_maps(object->discontinuous_uv_maps, [&](DiscontinuousUVMap_LWO2 const* map) {
        if (map->polygons != polygons) {
            return false;
        }
        name = &map->name;
        return true;
    });
    return name;
}

void SurfaceConversion_LWO2::secondary_triangle_uvs(std::string const& primary, PolygonList_LWO2 const* polygons, std::int32_t polygon_index,
                                                    std::array<std::int32_t, 3> const* point_indices,
                                                    std::array<Vector2<float>, 3>* second_uvs) const {
    auto const* points = polygons->points;
    auto const found = visit_maps(object->uv_maps, [&](UVMap_LWO2 const* map) {
        if (map->points != points || map->name == primary) {
            return false;
        }
        triangle_uvs(map->name.c_str(), polygons, polygon_index, point_indices, second_uvs);
        return true;
    });
    if (found) {
        return;
    }
    visit_maps(object->discontinuous_uv_maps, [&](DiscontinuousUVMap_LWO2 const* map) {
        if (map->polygons != polygons || map->name == primary) {
            return false;
        }
        triangle_uvs(map->name.c_str(), polygons, polygon_index, point_indices, second_uvs);
        return true;
    });
}

void SurfaceConversion_LWO2::texture_coordinates(PolygonList_LWO2 const* polygons, std::int32_t polygon_index,
                                                 std::array<std::int32_t, 3> const* point_indices, std::array<Vector2<float>, 3>* uvs,
                                                 std::array<Vector2<float>, 3>* second_uvs) const {
    Matrix4x3rm<float> transform = {.rows = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}}};
    transform.rotate_locally_around_x(-rotation.y);
    transform.rotate_locally_around_y(rotation.x);
    transform.rotate_locally_around_z(-rotation.z);
    transform.translate_locally(-center.x, -center.y, -center.z);
    *second_uvs = {};
    switch (projection) {
    case TextureProjection::planar_x:
    case TextureProjection::planar_y:
    case TextureProjection::planar_z:
        planar_uvs(projection, transform, polygons, point_indices, uvs);
        break;
    case TextureProjection::cylindrical_x:
    case TextureProjection::cylindrical_y:
    case TextureProjection::cylindrical_z:
        cylindrical_uvs(projection, polygons, point_indices, uvs);
        break;
    case TextureProjection::cubic:
        cubic_uvs(transform, polygons, point_indices, uvs);
        break;
    case TextureProjection::spherical_x:
    case TextureProjection::spherical_y:
    case TextureProjection::spherical_z:
        spherical_uvs(projection, polygons, point_indices, uvs);
        break;
    case TextureProjection::uv_map:
        triangle_uvs(uv_map.c_str(), polygons, polygon_index, point_indices, uvs);
        secondary_triangle_uvs(uv_map, polygons, polygon_index, point_indices, second_uvs);
        return;
    default:
        *uvs = {};
        break;
    }
    if (auto const* primary = primary_uv_map_name(polygons); primary != nullptr) {
        secondary_triangle_uvs(*primary, polygons, polygon_index, point_indices, second_uvs);
    }
}

void SurfaceConversion_LWO2::vertex_colors(PolygonList_LWO2 const* polygons, Polygon_LWO2 const*, std::array<std::int32_t, 3> const* point_indices,
                                           std::array<PackedColor, 3>* colors) const {
    for (auto& color : *colors) {
        color.channels = 0xffffffff;
    }
    auto const* points = polygons->points;
    auto const blend = [&](float value) { return vertex_color_intensity * value + (1.0f - vertex_color_intensity); };
    if (!rgb_map.empty()) {
        auto const* map = object->find_rgb_map(rgb_map.c_str(), points);
        if (map == nullptr) {
            return;
        }
        auto const count = points->count;
        for (std::size_t corner = 0; corner < 3; ++corner) {
            auto const index = (*point_indices)[corner];
            if (index < 0 || index >= count) {
                continue;
            }
            auto const& value = map->values[index];
            if (!value.assigned) {
                continue;
            }
            (*colors)[corner].set_red_fraction(blend(value.red));
            (*colors)[corner].set_green_fraction(blend(value.green));
            (*colors)[corner].set_blue_fraction(blend(value.blue));
        }
        return;
    }
    if (rgba_map.empty()) {
        return;
    }
    auto const* map = object->find_rgba_map(rgba_map.c_str(), points);
    if (map == nullptr) {
        return;
    }
    auto const count = points->count;
    for (std::size_t corner = 0; corner < 3; ++corner) {
        auto const index = (*point_indices)[corner];
        if (index < 0 || index >= count) {
            continue;
        }
        auto const& value = map->values[index];
        if (!value.assigned) {
            continue;
        }
        (*colors)[corner].set_red_fraction(blend(value.red));
        (*colors)[corner].set_green_fraction(blend(value.green));
        (*colors)[corner].set_blue_fraction(blend(value.blue));
        (*colors)[corner].set_alpha_fraction(blend(value.alpha));
    }
}

void SurfaceConversion_LWO2::triangle_uvs(char const* uv_map, PolygonList_LWO2 const* polygons, std::int32_t polygon_index,
                                          std::array<std::int32_t, 3> const* point_indices, std::array<Vector2<float>, 3>* uvs) const {
    auto const* points = polygons->points;
    auto const clear = [&] {
        for (auto& uv : *uvs) {
            uv = {.x = 0, .y = 0};
        }
    };
    if (auto const* map = object->find_uv_map(uv_map, points); map == nullptr) {
        clear();
    } else {
        auto const count = points->count;
        for (std::size_t corner = 0; corner < 3; ++corner) {
            auto const index = (*point_indices)[corner];
            if (index < 0 || index >= count) {
                (*uvs)[corner] = {.x = 0, .y = 0};
                continue;
            }
            auto const& value = map->values[index];
            if (!value.assigned) {
                clear();
                break;
            }
            (*uvs)[corner] = {.x = value.u, .y = value.v};
        }
    }
    auto const* discontinuous = object->find_discontinuous_uv_map(uv_map, polygons);
    if (discontinuous == nullptr) {
        return;
    }
    auto const count = static_cast<std::int32_t>(discontinuous->values.size());
    if (count < 1) {
        return;
    }
    std::int32_t found = 0;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const& value = discontinuous->values[static_cast<std::size_t>(index)];
        if (value.polygon != polygon_index) {
            continue;
        }
        std::size_t corner = 0;
        if (value.point == (*point_indices)[0]) {
            corner = 0;
        } else if (value.point == (*point_indices)[1]) {
            corner = 1;
        } else if (value.point == (*point_indices)[2]) {
            corner = 2;
        } else {
            continue;
        }
        (*uvs)[corner] = {.x = value.u, .y = value.v};
        if (++found == 3) {
            return;
        }
    }
}

void resolve_clip_path(JobState& job, std::string const& file, FilePath& path) {
    std::string text;
    if (is_ascii(file.c_str()) || is_valid_utf8(file.c_str())) {
        text = file;
    } else {
        Utf8Encoding encoding;
        for (std::size_t index = 0; index != file.size(); ++index) {
            encoding.encode_code_point(windows_1252_to_unicode(static_cast<std::int8_t>(file[index])));
            encoding.append_to(text);
        }
    }
    for (std::size_t index = 0; index != text.size(); ++index) {
        if (text[index] == '\\') {
            text[index] = '/';
        }
    }
    auto const is_drive_letter = [](char character) { return static_cast<std::uint32_t>((static_cast<std::uint8_t>(character) & 0xdf) - 0x41) < 0x1a; };
    if (text.size() >= 2 && text[1] == ':' && is_drive_letter(text[0])) {
        if (text.size() > 2 && text[2] != '/') {
            text.insert(2, 1, '/');
        }
        text.insert(0, 1, '/');
    }
    path.assign_string(text);
    if (path.text.c_str()[0] != '/') {
        return;
    }
    std::string message;
    auto& used_in = job.content().used_in;
    if (!used_in.empty()) {
        used_in.back().get_text(message);
        message.append(": ");
    }
    message.append(message.empty() ? "Lightwave file contains an absolute path: " : "Contains an absolute path: ");
    message.append(file.data(), file.size());
    auto& logs_used_in = job.content().logs_used_in;
    auto const previous_logs_used_in = logs_used_in;
    logs_used_in = true;
    job.add_message_formatted("%s", message.c_str());
    logs_used_in = previous_logs_used_in;
}

}

namespace engine {
namespace {
using namespace lightwave;

template <typename Layer>
void reset_mapping(Layer& layer) {
    layer.projection = TextureProjection::none;
    layer.center = {.x = 0, .y = 0, .z = 0};
    layer.size = {.x = 1, .y = 1, .z = 1};
    layer.rotation = {.x = 0, .y = 0, .z = 0};
    layer.wrap_width = 1;
    layer.wrap_height = 1;
}
}

void lightwave::SurfaceConversion_LWO2::reset(Object_LWO2 const* source_object) {
    object = source_object;
    reset_mapping(*this);
    for (auto& layer : further_layers) {
        reset_mapping(layer);
    }
}
}
