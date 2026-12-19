#pragma once

#include <sol/sol.hpp>

#include <cstdint>

namespace nolimits {

struct NLCoaster;

}

namespace nolimits::lua {

struct Train {
    NLCoaster* coaster = nullptr;
    std::int32_t index = 0;
};

void bind_train(sol::table types);

}
