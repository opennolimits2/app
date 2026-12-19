#pragma once

#include <cstdint>

namespace nolimits {
enum class BeamNodeType {
    standard_node = 0,
    flange = 1,
    small_nuts = 2,
    medium_nuts = 3,
    ledger_nuts_normal = 4,
    ledger_nuts_special = 5,
    ledger_bolts_special = 6,
};

constexpr bool is_bolted_beam_node(BeamNodeType type) {
    return type >= BeamNodeType::small_nuts && type <= BeamNodeType::ledger_bolts_special;
}
}
