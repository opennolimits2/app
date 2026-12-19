#include "nolimits/section.hpp"

#include "nolimits/brake_device.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/device.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_styles.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
void Segment::assign_owner(NLCoaster const* owner, Track const* track) {
    coaster = owner;
    range.track = *track;
}

std::int32_t Segment::infinity_mapped_slot() const {
    auto const switch_or_transfer = track()->is_switch_or_transfer();
    auto const magnetic_brakes = section->has_magnetic_brakes();
    auto const friction_tires = section->has_friction_tires();
    return !friction_tires && !magnetic_brakes ? static_cast<std::int32_t>(switch_or_transfer) : 1;
}

std::int32_t Segment::style_slot() const {
    return settings.style_slot;
}

double Segment::tie_spacing_factor() const {
    static constexpr std::array<double, 5> FACTORS = {2.0, 1.5, 4.0 / 3.0, 5.0 / 6.0, 2.0 / 3.0};
    auto const index = static_cast<std::uint32_t>(settings.tie_spacing) - 1;
    if (index > 4) {
        return 1.0;
    }
    return FACTORS[index];
}

Segment::Segment() = default;
}
