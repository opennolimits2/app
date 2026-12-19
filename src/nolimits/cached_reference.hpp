#pragma once

#include "engine/background_job.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

namespace nolimits {
struct CachedReference {
    engine::IntrusivePointer<engine::RefObject> object;

    bool operator<(CachedReference const& other) const;
};
}
