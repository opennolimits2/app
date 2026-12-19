#include "nolimits/band_m_sitdown_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/gear.hpp"

#include <cstdint>

namespace nolimits {
void BandMSitdownCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath BandMSitdownCoasterStyle::style_file_name() const {
    return engine::FilePath("bandm_sitdown/coasterstyle.xml");
}

engine::FilePath BandMSitdownCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 0) {
        return engine::FilePath("sitdownfront");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("sitdownmiddle");
    }
    return engine::FilePath("sitdownback");
}

engine::FilePath BandMSitdownCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("sitdownbogey");
}
}
