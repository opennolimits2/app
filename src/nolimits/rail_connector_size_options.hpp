#pragma once

#include "nolimits/rail_connector_size_option.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct RailConnectorSizeOptions {
    std::vector<RailConnectorSizeOption> options;
    double minimum = 0;
    double maximum = 0;

    void append_option(char const* name, double size, bool custom_size, bool is_default);
    void build_rail_connector_size_options(std::uint32_t kind);
    static std::int32_t option_index(std::int32_t kind, double size, bool custom_size_requested, double* result);
};
}
