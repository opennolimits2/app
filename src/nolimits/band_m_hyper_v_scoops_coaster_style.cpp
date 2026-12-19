#include "nolimits/band_m_hyper_v_scoops_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"
#include "nolimits/gear.hpp"

#include <cstdint>

namespace nolimits {
void BandMHyperVScoopsCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void BandMHyperVScoopsCoasterStyle::add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const {
    add_band_m_hyper_car_edit_objects(this, stack, car, car_index, car_count);
}

engine::FilePath BandMHyperVScoopsCoasterStyle::style_file_name() const {
    return engine::FilePath("bandm_vhyper/coasterstyle_scoops.xml");
}

engine::FilePath BandMHyperVScoopsCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 0) {
        return engine::FilePath("bmv_frontcar");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("bmv_middlecar");
    }
    return engine::FilePath("bmv_rearcar_scoop");
}

engine::FilePath BandMHyperVScoopsCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("bmv_bogey");
}
}
