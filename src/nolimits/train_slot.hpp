#pragma once

#include "engine/color.hpp"
#include "nolimits/car_setup.hpp"
#include "nolimits/park_file.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace nolimits {
struct TrainSlot {
    std::string name;
    std::array<CarSetup, 0x21> cars;
    CarSetup train_setup;
    bool backwards = false;
    bool removed_from_track = false;

    void reset();
    TrainSlot* assign(TrainSlot const& other);
    bool equals(TrainSlot const& other, std::int32_t car_count) const;
};
}
