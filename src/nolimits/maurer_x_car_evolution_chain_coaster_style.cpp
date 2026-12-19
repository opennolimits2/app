#include "nolimits/maurer_x_car_evolution_chain_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/settings.hpp"

#include <cstdint>

namespace nolimits {
engine::FilePath MaurerXCarEvolutionChainCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_count != 2) {
        if (car_count < 3) {
            return {};
        }
        if (car_index == 1) {
            return engine::FilePath("xcar_evo_2_front");
        }
        if (car_index == 0) {
            return engine::FilePath("xcar_evo_2_lead");
        }
        if (car_count - 1 != car_index) {
            return engine::FilePath("xcar_evo_2_middle");
        }
        return engine::FilePath("xcar_evo_2_rear");
    }
    if (car_index == 0) {
        return engine::FilePath("xcar_evo_2_lead");
    }
    return engine::FilePath("xcar_evo_2_singlerear");
}
}
