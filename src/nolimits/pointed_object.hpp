#pragma once

#include "engine/application_callback_handler.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/main.hpp"

namespace nolimits {
struct PointedObject {
    engine::IntrusivePointer<engine::RefObject> object;
    PointerSource source = PointerSource::none;

    static PointedObject& instance();
    void release();
};
}
