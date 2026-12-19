#include "nolimits/wood_magic.hpp"

#include "engine/allege.hpp"
#include "nolimits/terrain.hpp"

#include <cstdint>

namespace nolimits {
void WoodMagicChordSet::reset_wood_chord_set() {
    if (!used) {
        return;
    }
    for (auto& chord : chords) {
        chord.node = -1;
        chord.is_path_end = 0;
        chord.connection_blocked = false;
    }
    angle = 0;
    used = false;
}

WoodMagicChord const& WoodMagicChordSet::chord_at(std::int32_t index) const {
    ASSERT(static_cast<std::uint32_t>(index - 1) < 0xa6);
    return chords[static_cast<std::uint32_t>(index)];
}
}
