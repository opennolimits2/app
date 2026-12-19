#pragma once

#include "engine/htmlbrowser/h_span.hpp"
#include "engine/htmlbrowser/h_visible_style.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstddef>

namespace engine::htmlbrowser {
struct HBr : HSpan {
    ~HBr() override;

    IntrusivePointer<HVisibleStyle> style;
};
}
