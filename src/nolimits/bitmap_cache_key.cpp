#include "nolimits/bitmap_cache_key.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/file_path.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <algorithm>
#include <vector>

namespace nolimits {
bool BitmapCacheKey::operator<(BitmapCacheKey const& other) const {
    if (fix_alpha != other.fix_alpha) {
        return fix_alpha < other.fix_alpha;
    }
    return path.text < other.path.text;
}
}
