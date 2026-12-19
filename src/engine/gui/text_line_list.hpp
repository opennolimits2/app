#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <functional>
#include <vector>

namespace engine::gui {
struct TextLineList {
    std::vector<std::wstring> lines;
    std::int32_t count = 0;

    void add_line(std::wstring const& line);
};
}
