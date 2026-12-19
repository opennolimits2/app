#include "nolimits/station_overhangs.hpp"

#include "nolimits/section.hpp"

namespace nolimits {

double left_overhang_of_owner(NLSection const* owner, bool double_sided) {
    auto const gates_enabled = owner->settings.gates_disabled == 0;
    if (!owner->settings.right_entrance) {
        if (!double_sided) {
            return gates_enabled ? WIDE_OVERHANG : NARROW_OVERHANG;
        }
        return WIDE_OVERHANG;
    }
    if (double_sided) {
        return WIDE_OVERHANG;
    }
    return gates_enabled ? NARROW_OVERHANG : WIDE_OVERHANG;
}

double right_overhang_of_owner(NLSection const* owner, bool double_sided) {
    auto const gates_enabled = owner->settings.gates_disabled == 0;
    if (!owner->settings.right_entrance) {
        if (!double_sided) {
            return gates_enabled ? NARROW_OVERHANG : WIDE_OVERHANG;
        }
        return WIDE_OVERHANG;
    }
    if (double_sided) {
        return WIDE_OVERHANG;
    }
    return gates_enabled ? WIDE_OVERHANG : NARROW_OVERHANG;
}

}
