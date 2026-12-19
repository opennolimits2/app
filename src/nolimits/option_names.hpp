#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
struct OptionNames {
    std::vector<std::string> names;
    bool has_chain_lift = false;

    void add_unique(char const* name);
    bool has_option(char const* name) const;
    bool has_launch_version() const;
};
}
