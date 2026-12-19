#include "nolimits/style_colors.hpp"

#include <cstdint>

namespace nolimits {
void StyleColors::merge(StyleColors const& source, bool overwrite) {
    auto const take = [&](engine::PackedColor StyleColors::* color, std::uint32_t part) {
        if ((source.enabled_colors & part) != 0 && (overwrite || (enabled_colors & part) == 0)) {
            this->*color = source.*color;
        }
    };
    take(&StyleColors::car, CAR);
    take(&StyleColors::seat, SEAT);
    take(&StyleColors::harness, HARNESS);
    take(&StyleColors::bogie, BOGIE);
    take(&StyleColors::chassis, CHASSIS);
    take(&StyleColors::accent, ACCENT);
    take(&StyleColors::second_accent, SECOND_ACCENT);
    take(&StyleColors::wheel, WHEEL);
    take(&StyleColors::second_wheel, SECOND_WHEEL);
    take(&StyleColors::floor, FLOOR);
}
}
