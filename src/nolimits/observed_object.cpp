#include "nolimits/observed_object.hpp"

#include "engine/allege.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/observer.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
void ObservedObject::notify(std::int32_t change) {
    for (auto* observer : observers) {
        observer->notify(this, change);
    }
}

ObservedObject::~ObservedObject() = default;

void ObservedObject::add_observer(Observer* observer) {
    ASSERT(observer != nullptr);
    observers.push_back(observer);
}

void ObservedObject::remove_observer(Observer* observer) {
    auto count = observers.size();
    while (count != 0) {
        --count;
        if (observers[count] != observer) {
            continue;
        }
        observers.erase(observers.begin() + static_cast<std::ptrdiff_t>(count));
    }
}
}
