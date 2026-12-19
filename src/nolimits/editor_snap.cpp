#include "nolimits/editor_snap.hpp"

#include "nolimits/edit_view.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/settings.hpp"

namespace nolimits {
void EditorSnap::initialize(bool is_enabled, double multiplier, double divisor) {
    distance = 0;
    angle = 0;
    auto const* const settings = settings_instance();
    if (settings != nullptr) {
        distance = settings->snap_distance;
        angle = static_cast<double>(settings->snap_angle);
        if (multiplier != 1.0) {
            distance = multiplier * distance;
            angle = multiplier * angle;
        }
        if (divisor != 1.0) {
            distance = distance / divisor;
            angle = angle / divisor;
        }
    }
    enabled = is_enabled;
}
}
