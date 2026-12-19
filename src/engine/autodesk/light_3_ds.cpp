#include "engine/autodesk/autodesk_model.hpp"

#include "engine/autodesk/autodesk_reader.hpp"

namespace engine::autodesk {
Light_3DS const* Light_3DS::as_light() const {
    return this;
}
}
