#pragma once

#include "nolimits/editor.hpp"
#include "nolimits/pick_object_iterator.hpp"

#include <cstdint>

namespace nolimits {
struct QuerySelectedSupportPickObjectIterator : PickObjectIterator {
    NLCoaster* coaster = nullptr;
    Support* object = nullptr;
    bool several = false;

    bool scene_objects_enabled() const override;
    bool numbering_enabled() const override;
    NLCoaster* restricted_coaster() const override;
    void visit(void* object, std::int64_t at, std::uint64_t sub) override;
};
}
