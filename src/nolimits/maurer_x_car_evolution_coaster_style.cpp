#include "nolimits/maurer_x_car_evolution_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/settings.hpp"

#include <cstdint>

namespace nolimits {
engine::FilePath MaurerXCarEvolutionCoasterStyle::style_file_name() const {
    if (style_id != CoasterStyleId::maurer_x_car_evolution_chain) {
        return engine::FilePath("maurer_xcar_evo_style.xml");
    }
    return engine::FilePath("maurer_xcar_evo_chain_style.xml");
}

void MaurerXCarEvolutionCoasterStyle::complete_loading() {
    CoasterStyle::complete_loading();
    train_shape.has_chassis_color = true;
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}

void MaurerXCarEvolutionCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index,
                                                               std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath MaurerXCarEvolutionCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_count != 2) {
        if (car_count < 3) {
            return {};
        }
        if (car_index == 1) {
            return engine::FilePath("xcar_evo_front");
        }
        if (car_index == 0) {
            return engine::FilePath("xcar_evo_lead");
        }
        if (car_count - 1 != car_index) {
            return engine::FilePath("xcar_evo_middle");
        }
        return engine::FilePath("xcar_evo_rear");
    }
    if (car_index == 0) {
        return engine::FilePath("xcar_evo_lead");
    }
    return engine::FilePath("xcar_evo_singlerear");
}

engine::FilePath MaurerXCarEvolutionCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("xcar_evo_bogey");
}
}
