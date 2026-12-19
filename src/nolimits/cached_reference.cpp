#include "nolimits/cached_reference.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"

namespace nolimits {
bool CachedReference::operator<(CachedReference const& other) const {
    return object.get() < other.object.get();
}
}
