#include "nolimits/band_m_standup_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"
#include "nolimits/gear.hpp"

#include <cstdint>

namespace nolimits {
void BandMStandupCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void BandMStandupCoasterStyle::add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const {
    add_band_m_hyper_car_edit_objects(this, stack, car, car_index, car_count);
}

engine::FilePath BandMStandupCoasterStyle::style_file_name() const {
    return engine::FilePath("bandm_standup/coasterstyle.xml");
}

engine::FilePath BandMStandupCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 0) {
        return engine::FilePath("bmstandupfront");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("bmstandupmiddle");
    }
    return engine::FilePath("bmstanduprear");
}

engine::FilePath BandMStandupCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("bandm_bogiestandup");
}
}
