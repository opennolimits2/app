#include "engine/autodesk/autodesk_model.hpp"

#include "engine/autodesk/autodesk_reader.hpp"

namespace engine::autodesk {
Dummy_3DS const* Dummy_3DS::as_dummy() const {
    return this;
}
}
