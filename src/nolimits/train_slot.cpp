#include "nolimits/train_slot.hpp"

#include "nolimits/car_setup.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
void TrainSlot::reset() {
    backwards = false;
    removed_from_track = false;
    train_setup.reset();
    name.clear();
    for (auto& car : cars) {
        car.reset();
    }
}

TrainSlot* TrainSlot::assign(TrainSlot const& other) {
    name = other.name;
    if (this == &other) {
        for (auto& car : cars) {
            car.path.assign(car.path);
        }
        train_setup.path.assign(train_setup.path);
    } else {
        for (auto index = std::size_t{0}; index < cars.size(); ++index) {
            cars[index].assign(other.cars[index]);
        }
        train_setup.path.assign(other.train_setup.path);
        train_setup.entries.assign(other.train_setup.entries.begin(), other.train_setup.entries.end());
    }
    train_setup.colors = other.train_setup.colors;
    backwards = other.backwards;
    removed_from_track = other.removed_from_track;
    return this;
}

bool TrainSlot::equals(TrainSlot const& other, std::int32_t car_count) const {
    if (backwards != other.backwards) {
        return false;
    }
    if (removed_from_track != other.removed_from_track) {
        return false;
    }
    if (!train_setup.cores_equal(other.train_setup)) {
        return false;
    }
    if (name != other.name) {
        return false;
    }
    auto const compared_cars = car_count < 0x20 ? car_count : 0x20;
    if (compared_cars < 0) {
        return true;
    }
    if (!cars[0].cores_equal(other.cars[0])) {
        return false;
    }
    for (auto index = 1; index <= compared_cars; ++index) {
        if (!cars[index].cores_equal(other.cars[index])) {
            return false;
        }
    }
    return true;
}
}
