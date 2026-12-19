#pragma once

#include <sol/sol.hpp>

namespace nolimits {

struct NLCoaster;
struct NLSpecialTrack;

}

namespace nolimits::lua {

struct SpecialTrack {
    NLCoaster* coaster = nullptr;
    NLSpecialTrack* track = nullptr;
};

void bind_special_track(sol::table types);

}
