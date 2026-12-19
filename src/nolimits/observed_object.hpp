#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/observer.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct ObservedObject {
    std::vector<Observer*> observers;

    ~ObservedObject();
    void add_observer(Observer* observer);
    void remove_observer(Observer* observer);
    void notify(std::int32_t change);
};
}
