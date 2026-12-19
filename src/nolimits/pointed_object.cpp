#include "nolimits/pointed_object.hpp"

#include "nolimits/main.hpp"

namespace nolimits {
void PointedObject::release() {
    object.reset();
    source = PointerSource::none;
}

PointedObject& PointedObject::instance() {
    static PointedObject pointed;
    return pointed;
}
}
