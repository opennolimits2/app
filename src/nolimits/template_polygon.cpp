#include "nolimits/template_polygon.hpp"

#include "nolimits/creation_mesh_template.hpp"
#include "nolimits/template_corner_access.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace nolimits {
void TemplatePolygon::append_corners(TemplatePolygon const& source) {
    auto const source_size = source.corners.size();
    corners.reserve(corners.size() + source_size);
    auto const iterations = source_size > 1 ? source_size : 1;
    for (std::size_t index = 0; index != iterations; ++index) {
        corners.push_back(template_corner_at(source.corners, index));
    }
}
}
