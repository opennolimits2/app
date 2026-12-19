#pragma once

#include "engine/htmlbrowser/h_block.hpp"
#include "engine/htmlbrowser/h_visible_style.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::htmlbrowser {
enum class ListMarker {
    none,
    disc,
    circle,
};

struct HLI : HBlock {
    HLI(ListMarker item_marker, HVisibleStyle* item_style);
    ~HLI() override;
    void paint(gui::Graphics* graphics) override;
    std::int32_t natural_width() override;

    IntrusivePointer<HVisibleStyle> style;
    ListMarker marker = ListMarker::none;
};
}
