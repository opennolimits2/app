#include "nolimits/path_collision_quad.hpp"

#include "engine/vector.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/path_geometry.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
namespace {
void set_edge_plane(engine::Plane<float>* plane, PathOutlineVertex const& from, PathOutlineVertex const& to, float margin) {
    auto const first = from.offset_vertex(margin);
    auto const base = to.offset_vertex(margin);
    engine::Vector3<float> const top = {.x = base.x + 0.0f, .y = base.y + 1.0f, .z = base.z + 0.0f};
    plane->set_from_points(first, top, base, true);
}
}

std::uint32_t PathCollisionQuad::build_clip_planes(engine::Plane<float>* planes, float margin) const {
    if (static_cast<std::uint32_t>(vertex_count) - 3U > 1U) {
        return 0;
    }
    auto const raised_maximum = maximum_height + 0.2f;
    planes[0].normal = {.x = 0.0f, .y = -1.0f, .z = 0.0f};
    auto const lowered = 0.0f - raised_maximum;
    planes[0].offset = -(lowered + 0.0f);
    auto const lowered_minimum = minimum_height + (-0.2f);
    planes[1].normal = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    planes[1].offset = -(lowered_minimum + 0.0f);
    set_edge_plane(&planes[2], vertices[0], vertices[1], margin);
    set_edge_plane(&planes[3], vertices[1], vertices[2], margin);
    if (vertex_count != 3) {
        set_edge_plane(&planes[4], vertices[2], vertices[3], margin);
        set_edge_plane(&planes[5], vertices[3], vertices[0], margin);
        return 6;
    }
    set_edge_plane(&planes[4], vertices[2], vertices[0], margin);
    return 5;
}

PathCollisionQuad::PathCollisionQuad(PathOutlineVertex const& first, PathOutlineVertex const& second, PathOutlineVertex const& third,
                                     PathOutlineVertex const& fourth)
    : vertices({first, second, third, fourth}), vertex_count(4) {
    auto const first_height = first.position.y;
    auto const second_height = second.position.y;
    auto const third_height = third.position.y;
    auto const fourth_height = fourth.position.y;
    auto maximum = first_height < second_height ? second_height : first_height;
    maximum = maximum < third_height ? third_height : maximum;
    maximum = maximum < fourth_height ? fourth_height : maximum;
    auto minimum = second_height < first_height ? second_height : first_height;
    minimum = third_height < minimum ? third_height : minimum;
    minimum = fourth_height < minimum ? fourth_height : minimum;
    minimum_height = minimum;
    maximum_height = maximum;
}
}
