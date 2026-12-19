#pragma once

#include <sol/sol.hpp>

namespace nolimits {

struct NLCoaster;

}

namespace nolimits::lua {

struct Coaster {
    NLCoaster* coaster = nullptr;
};

void bind_coaster(sol::table types);
void dispatch_block_system_events(NLCoaster* coaster);
void forget_block_system_controller(NLCoaster* coaster);

}
