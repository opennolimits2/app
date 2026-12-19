#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
struct RailConnectorSizeOption {
    std::string name;
    double size = 0;
    bool custom_size = false;
    bool is_default = false;

    RailConnectorSizeOption() = default;
    RailConnectorSizeOption(char const* name, double size, bool custom_size, bool is_default);
};
}
