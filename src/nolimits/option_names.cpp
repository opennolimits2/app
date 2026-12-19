#include "nolimits/option_names.hpp"

#include "engine/lowlevelshader/contains_name.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/track_segment_build.hpp"

#include <algorithm>

namespace nolimits {
bool OptionNames::has_option(char const* name) const {
    return engine::lowlevelshader::contains_name(&names, &name);
}

bool OptionNames::has_launch_version() const {
    return has_option("launchversion");
}

void OptionNames::add_unique(char const* name) {
    if (std::find(names.begin(), names.end(), name) != names.end()) {
        return;
    }
    names.emplace_back();
    names.back().assign(name);
}
}
