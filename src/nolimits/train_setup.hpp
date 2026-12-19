#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/train_slot.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
struct TrainSetup {
    std::array<TrainSlot, 0x20> trains;
    std::uint8_t train_count = 0;
    std::uint8_t cars_per_train = 1;

    TrainSetup* assign(TrainSetup const& other);
    bool equals(TrainSetup const& other) const;
};

}
