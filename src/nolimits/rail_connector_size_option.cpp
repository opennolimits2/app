#include "nolimits/rail_connector_size_option.hpp"

#include <cstdint>

namespace nolimits {
RailConnectorSizeOption::RailConnectorSizeOption(char const* name, double size, bool custom_size, bool is_default)
    : name(name), size(size), custom_size(custom_size), is_default(is_default) {
}
}
