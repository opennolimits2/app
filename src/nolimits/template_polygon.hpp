#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/face_list.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>
#include <map>
#include <vector>

namespace nolimits {
struct TemplatePolygon {
    engine::IntrusivePointer<engine::RefObject> material;
    std::vector<std::int32_t> corners;

    void append_corners(TemplatePolygon const& source);
};
}
