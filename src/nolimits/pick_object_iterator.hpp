#pragma once

#include <cstdint>

namespace nolimits {
struct NLCoaster;

struct PickObjectIterator {
    bool finished = false;

    virtual ~PickObjectIterator() = default;
    virtual bool scene_objects_enabled() const;
    virtual bool coasters_enabled() const;
    virtual bool numbering_enabled() const;
    virtual NLCoaster* restricted_coaster() const;
    virtual void visit(void* object, std::int64_t at, std::uint64_t sub) = 0;
};
}
