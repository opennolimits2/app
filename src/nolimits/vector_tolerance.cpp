#include "nolimits/vector_tolerance.hpp"

#include <cmath>

namespace nolimits {

namespace {

bool differs_beyond(double first, double second, double tolerance) {
    return first != second && std::fabs(first - second) > tolerance;
}

}

bool vectors_nearly_equal(engine::Vector3<double> const* first, engine::Vector3<double> const* second, double tolerance) {
    if (differs_beyond(first->x, second->x, tolerance)) {
        return false;
    }
    if (differs_beyond(first->y, second->y, tolerance)) {
        return false;
    }
    return !differs_beyond(first->z, second->z, tolerance);
}

}
