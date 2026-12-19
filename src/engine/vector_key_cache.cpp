#include "engine/vector_key_cache.hpp"

#include "engine/scalar_math.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
bool VectorKeyCache::interpolates(std::int32_t index, std::size_t count, double at_time) const {
    if (index + 1 >= static_cast<std::int32_t>(count)) {
        return false;
    }
    if (time >= at_time) {
        return false;
    }
    return !(inverse_duration == 0);
}
}
