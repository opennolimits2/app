#include "nolimits/path_outlines.hpp"

#include "engine/vector.hpp"
#include "nolimits/path_geometry.hpp"

namespace nolimits {
void PathOutlines::push_centre_point(double x, double height, double z) {
    auto const lowered = height + -0.05f;
    centre_line.push_back({.x = static_cast<float>(x), .y = static_cast<float>(lowered), .z = static_cast<float>(z)});
}
}
