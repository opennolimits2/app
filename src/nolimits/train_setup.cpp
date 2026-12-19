#include "nolimits/train_setup.hpp"

#include <array>
#include <cstddef>

namespace nolimits {

TrainSetup* TrainSetup::assign(TrainSetup const& other) {
    for (auto index = std::size_t{0}; index < trains.size(); ++index) {
        trains[index].assign(other.trains[index]);
    }
    train_count = other.train_count;
    cars_per_train = other.cars_per_train;
    return this;
}

bool TrainSetup::equals(TrainSetup const& other) const {
    if (cars_per_train != other.cars_per_train) {
        return false;
    }
    if (train_count != other.train_count) {
        return false;
    }
    for (auto index = 0; index < train_count; ++index) {
        if (!trains[index].equals(other.trains[index], cars_per_train)) {
            return false;
        }
    }
    return true;
}
}
