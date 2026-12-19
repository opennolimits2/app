#include "engine/gui/text_line_list.hpp"

#include "engine/gui/gui_font.hpp"
#include "engine/runtime_exception.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>

namespace engine::gui {
void TextLineList::add_line(std::wstring const& line) {
    if (count == std::numeric_limits<std::int32_t>::max()) {
        engine::throw_runtime_exception("Too many lines");
    }
    if (count == static_cast<std::int32_t>(lines.size())) {
        lines.emplace_back(line);
    } else if (auto& slot = lines[count]; &slot != &line) {
        slot.assign(line);
    }
    count = count + 1;
}
}
