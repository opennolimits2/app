#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>
#include <string>

namespace engine::gui {
struct Graphics;
}

namespace engine::htmlbrowser {
struct HBase : RefObject {
    virtual bool find_anchor(std::string const& anchor_name, std::int32_t* x, std::int32_t* y) = 0;
    virtual void paint(gui::Graphics* graphics) = 0;

    gui::Rect rect;
};
}
