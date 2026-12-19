#pragma once

#include <cstdint>

namespace nolimits {
enum class SupportHandleType {
    none = 0,
    free_node = 1,
    footer_node = 2,
    rail_node = 3,
    beam_node = 4,
    beam = 127,
    rail_connector = 128,
};
}
