#include "nolimits/pick_object_iterator.hpp"

#include "nolimits/coaster.hpp"

namespace nolimits {
bool PickObjectIterator::scene_objects_enabled() const {
    return true;
}

bool PickObjectIterator::coasters_enabled() const {
    return true;
}

bool PickObjectIterator::numbering_enabled() const {
    return true;
}

NLCoaster* PickObjectIterator::restricted_coaster() const {
    return nullptr;
}
}
