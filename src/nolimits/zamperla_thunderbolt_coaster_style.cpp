#include "nolimits/zamperla_thunderbolt_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style_car_modules.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/track_slot_modules.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/train_assembly.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {
namespace {
struct ThunderboltSeat {
    float x;
    float y;
    float z;
};

constexpr std::array THUNDERBOLT_SEATS = {
    ThunderboltSeat{0.7f, 1.0f, -0.317f}, ThunderboltSeat{0.0f, 1.0f, -0.317f},
    ThunderboltSeat{-0.7f, 1.0f, -0.317f}, ThunderboltSeat{0.7f, 1.075f, 0.783f},
    ThunderboltSeat{0.0f, 1.075f, 0.783f}, ThunderboltSeat{-0.7f, 1.075f, 0.783f},
    ThunderboltSeat{0.7f, 1.15f, 1.883f}, ThunderboltSeat{0.0f, 1.15f, 1.883f},
    ThunderboltSeat{-0.7f, 1.15f, 1.883f},
};
}

SlotModuleLists ZamperlaThunderboltCoasterStyle::load_car_modules(engine::JobState*, OptionNames const*, std::int32_t car_index,
                                                                    std::int32_t) const {
    SlotModuleLists lists;
    auto const remainder = car_index % 2;
    if (remainder != 0 && remainder != 1) {
        return lists;
    }
    if (remainder == 1) {
        lists.emplace_module(engine::FilePath("zthunder_reargear"));
        return lists;
    }
    lists.emplace_module(engine::FilePath("zthunder_car"));
    for (auto const& seat : THUNDERBOLT_SEATS) {
        lists.emplace_module(engine::FilePath("zthunder_seat"), {.x = seat.x, .y = seat.y, .z = seat.z});
    }
    return lists;
}

SlotModuleLists ZamperlaThunderboltCoasterStyle::load_gear_modules(engine::JobState*, OptionNames const*, std::int32_t gear_index,
                                                                     std::int32_t) const {
    SlotModuleLists lists;
    auto const remainder = gear_index % 2;
    if (remainder != 0 && remainder != 1) {
        return lists;
    }
    lists.emplace_module(engine::FilePath("zthunder_bogie_common"));
    if (remainder == 1) {
        lists.emplace_module(engine::FilePath("zthunder_bogie_back_asteer"));
        return lists;
    }
    lists.emplace_module(engine::FilePath("zthunder_bogie_front_asteer"));
    return lists;
}

std::unique_ptr<NLTrain> ZamperlaThunderboltCoasterStyle::create_train(std::uint8_t car_count) {
    auto train = std::make_unique<NLTrain>(shared_from_this());
    auto const& steering = train_shape.a_steering;
    auto const track_width = track_style->core.track_width;
    auto const count = std::max<std::int32_t>(car_count, 1);
    auto const make_gear = [&](std::int32_t car_index, double steering_bar_offset_z) {
        return make_steering_gear(car_index, true, false, steering.half_wheel_offset_z, steering.coupler_offset, track_width, steering.yaw_offset_x, steering.pitch_offset_y, steering.steering_bar_offset_x,
                                  steering_bar_offset_z);
    };
    auto offset = 0.0;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const car_index = index + 1;
        auto const front_gear = make_gear(car_index, steering.steering_bar_offset_z);
        train->add_gear(front_gear, offset);
        auto const rear_gear = make_gear(car_index, -steering.steering_bar_offset_z);
        offset = steering.gear_offset_z + offset;
        train->add_gear(rear_gear, offset);
        auto const front_car = make_front_balanced_car(car_index);
        attach_gears(*front_car, front_gear, rear_gear);
        train->add_car(front_car);
        auto const rear_car = make_back_balanced_car(car_index);
        attach_gears(*rear_car, front_gear, rear_gear);
        train->add_car(rear_car);
        link_carrier(*front_gear, front_car, 0.0);
        link_carrier(*rear_gear, rear_car, 0.0);
        rear_gear->coupled_at_pivot = true;
        auto const advanced_offset = offset + 1.25 + 1.25;
        if (index < count - 1) {
            offset = advanced_offset;
        }
    }
    return train;
}

void ZamperlaThunderboltCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}

bool ZamperlaThunderboltCoasterStyle::apply_default_colors(CoasterStyleSettings* settings) const {
    CoasterStyle::apply_default_colors(settings);
    settings->chassis_color = 0xff0f0f0f;
    settings->car_color = 0xff0000ff;
    settings->seat_color = 0xff808080;
    settings->harness_color = 0xff0f0f0f;
    settings->gear_color = 0xff0f0f0f;
    return true;
}

engine::FilePath ZamperlaThunderboltCoasterStyle::style_file_name() const {
    return engine::FilePath("zamperla_thunderbolt_style.xml");
}
}
