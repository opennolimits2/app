#include "nolimits/coaster_style_trains.hpp"

#include "nolimits/car.hpp"
#include "nolimits/coupler_gear.hpp"
#include "nolimits/double_suspended_car.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/maurer_s_wing_coaster_style.hpp"
#include "nolimits/maurer_spinning_car.hpp"
#include "nolimits/maurer_spinning_coaster_style.hpp"
#include "nolimits/ptc2_wooden_coaster_style.hpp"
#include "nolimits/ptc3_wooden_coaster_style.hpp"
#include "nolimits/ptc_front_balanced_car.hpp"
#include "nolimits/scenic_railroad_coaster_style.hpp"
#include "nolimits/scenic_railroad_loco_car.hpp"
#include "nolimits/spinning_car.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/train_assembly.hpp"
#include "nolimits/zamperla_spinning_car.hpp"
#include "nolimits/zamperla_spinning_coaster_style.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>

namespace nolimits {
namespace {
constexpr double PTC_PIVOT_HEIGHT = 0.196;
constexpr double PTC_COUPLER_GAP = 0.45;
constexpr double PTC_COUPLER_RUN = 0.4;
constexpr double PTC_FIRST_COUPLING_OFFSET = -0.32;

std::shared_ptr<Car> make_ptc_car(std::int32_t index) {
    return std::make_shared<PTCFrontBalancedCar>(index);
}

void assign_gears(std::shared_ptr<Car> const& car, std::shared_ptr<Gear> const& front_gear, std::shared_ptr<Gear> const& rear_gear) {
    auto& suspended_car = *static_cast<DoubleSuspendedCar*>(car.get());
    suspended_car.front_gear = front_gear;
    suspended_car.rear_gear = rear_gear;
}

double maurer_rear_gear_offset(CoasterStyle const& style, double offset) {
    return style.train_shape.simple_steering.gear_offset_z + offset;
}

double maurer_first_carrier_offset(CoasterStyle const& style) {
    return style.train_shape.simple_steering.gear_offset_z * -0.5;
}

double maurer_second_carrier_offset(CoasterStyle const& style) {
    return style.train_shape.simple_steering.gear_offset_z * 0.5;
}

}

std::unique_ptr<NLTrain> CoasterStyle::create_ptc_train(std::uint8_t car_count, PtcTrainParameters const& parameters) {
    auto train = std::make_unique<NLTrain>(shared_from_this());
    std::shared_ptr<Gear> front_gear;
    std::shared_ptr<Gear> rear_gear;
    std::shared_ptr<Gear> coupler;
    std::shared_ptr<Car> car;
    auto const count = std::max<std::int32_t>(car_count, 1);
    auto offset = 0.0;
    auto index = 0;
    for (;;) {
        auto const car_index = index + 1;
        front_gear = make_single_wheel_gear(car_index, parameters.pivot_height, 0.0);
        train->add_gear(front_gear, offset);
        auto const has_leading_gears = index == 0 && parameters.first_car_gear_spacings != nullptr;
        if (has_leading_gears) {
            for (auto const spacing : {(*parameters.first_car_gear_spacings)[0], (*parameters.first_car_gear_spacings)[1]}) {
                auto const leading_gear = make_single_wheel_gear(car_index, parameters.pivot_height, 0.0);
                offset = offset + spacing;
                train->add_gear(leading_gear, offset);
            }
        }
        rear_gear = make_single_wheel_gear(car_index, parameters.pivot_height, 0.0);
        offset = offset + (has_leading_gears ? (*parameters.first_car_gear_spacings)[2] : parameters.gear_spacing);
        train->add_gear(rear_gear, offset);
        car = parameters.make_car(car_index);
        assign_gears(car, front_gear, rear_gear);
        train->add_car(car);
        if (coupler != nullptr) {
            auto& previous_coupler = *static_cast<CouplerGear*>(coupler.get());
            previous_coupler.coupled_cars[0] = car;
            previous_coupler.coupling_offsets[0] = parameters.first_coupling_offset;
        }
        if (static_cast<std::uint32_t>(index) < static_cast<std::uint32_t>(count - 1)) {
            coupler = make_coupler_gear(index + 2, train_shape.third_trace_height);
            offset = offset + parameters.coupler_gap;
            train->add_gear(coupler, offset);
            auto& next_coupler = *static_cast<CouplerGear*>(coupler.get());
            next_coupler.coupled_cars[1] = car;
            offset = offset + parameters.coupler_run;
            next_coupler.coupling_offsets[1] = parameters.second_coupling_offset;
        }
        index = car_index;
        if (count == car_index) {
            break;
        }
    }
    return train;
}

std::unique_ptr<NLTrain> CoasterStyle::create_balanced_train(std::uint8_t car_count, BalancedTrainParameters const& parameters) {
    auto train = std::make_unique<NLTrain>(shared_from_this());
    std::shared_ptr<Gear> front_gear;
    std::shared_ptr<Gear> rear_gear;
    std::shared_ptr<Car> car;
    std::shared_ptr<Car> first_car;
    auto const count = std::max<std::int32_t>(car_count, 1);
    first_car = make_front_balanced_car(parameters.first_car_index);
    front_gear = make_single_wheel_gear(parameters.first_gear_index, parameters.pivot_height, parameters.coupling_distance);
    train->add_gear(front_gear, 0.0);
    rear_gear = make_single_wheel_gear(parameters.second_gear_index, parameters.pivot_height, parameters.coupling_distance);
    train->add_gear(rear_gear, parameters.first_gear_offset);
    assign_gears(first_car, front_gear, rear_gear);
    train->add_car(first_car);
    auto offset = parameters.first_gear_offset;
    auto index = 0;
    for (;;) {
        ++index;
        if (rear_gear == nullptr) {
            rear_gear = make_single_wheel_gear(index, parameters.pivot_height, parameters.coupling_distance);
            offset = offset + parameters.gear_offset_step;
            train->add_gear(rear_gear, offset);
        }
        car = make_back_balanced_car(index);
        assign_gears(car, front_gear, rear_gear);
        train->add_car(car);
        front_gear = rear_gear;
        rear_gear.reset();
        if (index == count) {
            break;
        }
    }
    return train;
}

std::unique_ptr<NLTrain> PTC2WoodenCoasterStyle::create_train(std::uint8_t car_count) {
    return create_ptc_train(car_count,
                            {.make_car = &make_ptc_car,
                             .pivot_height = PTC_PIVOT_HEIGHT,
                             .gear_spacing = 1.242,
                             .coupler_gap = PTC_COUPLER_GAP,
                             .coupler_run = PTC_COUPLER_RUN,
                             .first_coupling_offset = PTC_FIRST_COUPLING_OFFSET,
                             .second_coupling_offset = 1.52,
                             .first_car_gear_spacings = nullptr});
}

std::unique_ptr<NLTrain> PTC3WoodenCoasterStyle::create_train(std::uint8_t car_count) {
    return create_ptc_train(car_count,
                            {.make_car = &make_ptc_car,
                             .pivot_height = PTC_PIVOT_HEIGHT,
                             .gear_spacing = 2.082,
                             .coupler_gap = PTC_COUPLER_GAP,
                             .coupler_run = PTC_COUPLER_RUN,
                             .first_coupling_offset = PTC_FIRST_COUPLING_OFFSET,
                             .second_coupling_offset = 2.38,
                             .first_car_gear_spacings = nullptr});
}

std::unique_ptr<NLTrain> MaurerSWingCoasterStyle::create_train(std::uint8_t car_count) {
    return create_average_train(car_count,
                                {.rear_gear_offset = &maurer_rear_gear_offset,
                                 .first_carrier_offset = &maurer_first_carrier_offset,
                                 .second_carrier_offset = &maurer_second_carrier_offset,
                                 .make_extra_car = nullptr,
                                 .coupler_gap = 0.65,
                                 .first_coupling_offset = -1.08,
                                 .second_coupling_offset = 1.08});
}

std::unique_ptr<NLTrain> MaurerSpinningCoasterStyle::create_train(std::uint8_t car_count) {
    return create_average_train(car_count,
                                {.rear_gear_offset = &maurer_rear_gear_offset,
                                 .first_carrier_offset = &maurer_first_carrier_offset,
                                 .second_carrier_offset = &maurer_second_carrier_offset,
                                 .make_extra_car = [](CoasterStyle const&, std::shared_ptr<Car> const& car) -> std::shared_ptr<Car> {
                                     return std::shared_ptr<SpinningCar>(new MaurerSpinningCar(car));
                                 },
                                 .coupler_gap = 0.65,
                                 .first_coupling_offset = -1.08,
                                 .second_coupling_offset = 1.08});
}

std::unique_ptr<NLTrain> ZamperlaSpinningCoasterStyle::create_train(std::uint8_t car_count) {
    return create_average_train(car_count,
                                {.rear_gear_offset = &maurer_rear_gear_offset,
                                 .first_carrier_offset = nullptr,
                                 .second_carrier_offset = nullptr,
                                 .make_extra_car = [](CoasterStyle const&, std::shared_ptr<Car> const& car) -> std::shared_ptr<Car> {
                                     return std::make_shared<ZamperlaSpinningCar>(car);
                                 },
                                 .coupler_gap = 0.8,
                                 .first_coupling_offset = -1.1,
                                 .second_coupling_offset = 1.1});
}

std::unique_ptr<NLTrain> ScenicRailroadCoasterStyle::create_train(std::uint8_t car_count) {
    auto train = std::make_unique<NLTrain>(shared_from_this());
    std::shared_ptr<Car> loco_car;
    std::shared_ptr<Car> first_car;
    std::shared_ptr<Car> last_car;
    std::shared_ptr<Gear> coupler;
    auto const count = std::max<std::int32_t>(car_count, 1);
    {
        auto const first_gear = make_single_wheel_gear(0, 0.0, 0.0);
        train->add_gear(first_gear, 0.0);
        auto const second_gear = make_double_wheel_railroad_gear(0, 0.68);
        train->add_gear(second_gear, 1.527);
        loco_car = std::make_shared<ScenicRailroadLocoCar>(0, 0.31);
        last_car = loco_car;
        assign_gears(loco_car, first_gear, second_gear);
        train->add_car(loco_car);
    }
    {
        auto const bridge_coupler = make_coupler_gear(0, 0.7);
        static_cast<CouplerGear*>(bridge_coupler.get())->coupled_cars[1] = loco_car;
        (*static_cast<CouplerGear*>(bridge_coupler.get())).coupling_offsets[1] = 3.019;
        train->add_gear(bridge_coupler, 5.046);
        auto const first_gear = make_double_wheel_railroad_gear(0, 0.325);
        train->add_gear(first_gear, 6.086);
        auto const second_gear = make_double_wheel_railroad_gear(0, 0.325);
        train->add_gear(second_gear, 8.086);
        first_car = make_front_balanced_car(0);
        last_car = first_car;
        assign_gears(first_car, first_gear, second_gear);
        train->add_car(first_car);
        static_cast<CouplerGear*>(bridge_coupler.get())->coupled_cars[0] = first_car;
        (*static_cast<CouplerGear*>(bridge_coupler.get())).coupling_offsets[0] = -0x1.0e5604189375p-1;
        coupler = make_coupler_gear(0, 0.7);
        static_cast<CouplerGear*>(coupler.get())->coupled_cars[1] = first_car;
        (*static_cast<CouplerGear*>(coupler.get())).coupling_offsets[1] = 2.5;
        train->add_gear(coupler, 0x1.24083126e978ep3);
    }
    auto position = 10.576;
    auto index = 0;
    for (;;) {
        auto const first_gear = make_double_wheel_railroad_gear(index, 0.5);
        train->add_gear(first_gear, position);
        auto const second_gear = make_double_wheel_railroad_gear(index, 0.5);
        position = position + 10.0;
        train->add_gear(second_gear, position);
        {
            auto const car = make_front_balanced_car(index);
            last_car = car;
            assign_gears(car, first_gear, second_gear);
            train->add_car(car);
            static_cast<CouplerGear*>(coupler.get())->coupled_cars[0] = car;
            (*static_cast<CouplerGear*>(coupler.get())).coupling_offsets[0] = -1.0;
        }
        if (static_cast<std::uint32_t>(index + 1) < static_cast<std::uint32_t>(count)) {
            coupler = make_coupler_gear(index, 0.7);
            static_cast<CouplerGear*>(coupler.get())->coupled_cars[1] = last_car;
            (*static_cast<CouplerGear*>(coupler.get())).coupling_offsets[1] = 11.0;
            position = position + 1.45;
            train->add_gear(coupler, position);
            position = position + 1.45;
        }
        index = index + 1;
        if (count == index) {
            break;
        }
    }
    return train;
}
}
