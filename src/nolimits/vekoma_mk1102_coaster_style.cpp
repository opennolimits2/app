#include "nolimits/vekoma_mk1102_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_car_modules.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/track_slot_modules.hpp"

#include <cstdint>

namespace nolimits {
SlotModuleLists VekomaMK1102CoasterStyle::load_car_modules(engine::JobState*, OptionNames const*, std::int32_t car_index,
                                                             std::int32_t car_count) const {
    SlotModuleLists lists;
    if (car_index == 0) {
        lists.emplace_module(engine::FilePath("car_zero"));
        lists.emplace_module(engine::FilePath("car_cover_zero"));
        return lists;
    }
    lists.emplace_module(engine::FilePath("car_common.lws"));
    if (car_index == 1) {
        lists.emplace_module(engine::FilePath("car_rear1"));
        lists.emplace_module(engine::FilePath("car_rear3"));
        lists.emplace_module(engine::FilePath("car_front"));
        lists.emplace_module(engine::FilePath("car_cover_front"));
        return lists;
    }
    lists.emplace_module(engine::FilePath("car_rear1"));
    lists.emplace_module(engine::FilePath("car_rear2"));
    if (car_count - 1 == car_index) {
        lists.emplace_module(engine::FilePath("car_cover"));
        return lists;
    }
    lists.emplace_module(engine::FilePath("car_rear3"));
    lists.emplace_module(engine::FilePath("car_cover"));
    return lists;
}

void VekomaMK1102CoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

void VekomaMK1102CoasterStyle::complete_loading() {
    train_shape.flyer_type = FlyerType::vekoma_mk1102_car;
    train_shape.default_harness_sound = HarnessSound::hydraulic;
    four_dimensional = true;
    four_dimensional_limited = false;
    four_dimensional_minimum_offset = 0.0;
    four_dimensional_maximum_offset = 0.0;
}

engine::FilePath VekomaMK1102CoasterStyle::style_file_name() const {
    return engine::FilePath("vek_mk1102_style.xml");
}

void VekomaMK1102CoasterStyle::apply_four_dimensional_rotation(double parameter, double, engine::Matrix4x3rm<float>& frame) const {
    frame.rotate_locally_around_y(static_cast<float>(parameter * -0.017453292519943295));
    frame.rotate_locally_around_x(-1.57079637f);
    frame.rotate_locally_around_y(3.14159274f);
}

engine::FilePath VekomaMK1102CoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("bogie.lws");
}
}
