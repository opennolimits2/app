#include "engine/autodesk/autodesk_model.hpp"

#include "engine/autodesk/autodesk_reader.hpp"

namespace engine::autodesk {
Instance_3DS const* Instance_3DS::as_instance() const {
    return this;
}
}
