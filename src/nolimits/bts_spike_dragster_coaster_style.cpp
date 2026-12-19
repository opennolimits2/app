#include "nolimits/bts_spike_dragster_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/coaster_styles.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/simple_steering_gear.hpp"
#include "nolimits/track_style.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {
namespace {
constexpr std::array<engine::Vector3<float>, 8> BTS_SPIKE_DRAGSTER_AXLE_BOX = {{
    {0.52f, 0.32f, -0.46f},
    {0.44f, 0.32f, 0.44f},
    {-0.44f, 0.32f, 0.44f},
    {-0.52f, 0.32f, -0.46f},
    {0.52f, -0.76f, -0.66f},
    {0.44f, -0.62f, 0.44f},
    {-0.44f, -0.62f, 0.44f},
    {-0.52f, -0.76f, -0.66f},
}};
}

void BTSSpikeDragsterCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index,
                                                           std::uint64_t gear_count) const {
    auto const remainder = static_cast<std::int32_t>(gear_index) % 3;
    if (remainder == 2) {
        return;
    }
    if (remainder == 0) {
        auto const* const simple_gear = dynamic_cast<SimpleSteeringGear const*>(gear);
        if (simple_gear != nullptr) {
            stack->append_matrix(simple_gear->axle_frame);
            stack->add_box_lines(BTS_SPIKE_DRAGSTER_AXLE_BOX.data());
            stack->pop();
        }
    }
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

std::unique_ptr<NLTrain> BTSSpikeDragsterCoasterStyle::create_train(std::uint8_t car_count) {
    return create_average_train(car_count,
                                {.rear_gear_offset = [](CoasterStyle const&, double offset) { return offset + 1.43 + 1.43; },
                                 .first_carrier_offset = [](CoasterStyle const&) { return -0.715; },
                                 .second_carrier_offset = [](CoasterStyle const&) { return 0.715; },
                                 .make_extra_car = nullptr,
                                 .coupler_gap = 0.65,
                                 .first_coupling_offset = -1.08,
                                 .second_coupling_offset = 1.08});
}

engine::FilePath BTSSpikeDragsterCoasterStyle::style_file_name() const {
    return engine::FilePath("bts_spike_dragster_style.xml");
}

void BTSSpikeDragsterCoasterStyle::complete_loading() {
    CoasterStyle::complete_loading();
    train_shape.has_chassis_color = true;
}

engine::FilePath BTSSpikeDragsterCoasterStyle::car_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("car.lws");
}

engine::FilePath BTSSpikeDragsterCoasterStyle::gear_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index % 3 == 1) {
        return engine::FilePath("gear_back");
    }
    if (car_index % 3 != 0) {
        return {};
    }
    return engine::FilePath("gear_front");
}
}
