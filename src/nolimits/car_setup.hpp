#pragma once

#include "engine/file_path.hpp"
#include "nolimits/individual_car_entry.hpp"
#include "nolimits/no_limits2_individual_car_setup_chunk.hpp"
#include "nolimits/style_colors.hpp"

#include <vector>

namespace nolimits {
struct CarSetup {
    engine::FilePath path;
    std::vector<IndividualCarEntry> entries;
    StyleColors colors;

    CarSetup();
    void reset();
    void clear_entries();
    CarSetup* assign(CarSetup const& other);
    bool cores_equal(CarSetup const& other) const;
    void assign_from_chunk(NoLimits2IndividualCarSetupChunk const& source);
    bool has_setup() const;
};
}
