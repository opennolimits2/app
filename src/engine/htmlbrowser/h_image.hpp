#pragma once

#include "engine/htmlbrowser/h_span.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct Bitmap;
}

namespace engine::htmlbrowser {
struct HImage : HSpan {
    ~HImage() override;
    void paint(gui::Graphics* graphics) override;
    std::int32_t natural_width() override;

    IntrusivePointer<Bitmap> image;
    std::int32_t link_border_width = 2;
    std::int32_t border_width = 0;
    bool has_alpha = false;
};
}
