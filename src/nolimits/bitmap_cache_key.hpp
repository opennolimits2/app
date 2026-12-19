#pragma once

#include "engine/file_path.hpp"

namespace nolimits {
struct BitmapCacheKey {
    engine::FilePath path;
    bool fix_alpha = false;

    BitmapCacheKey(engine::FilePath const& source, bool fix_alpha) : path(source), fix_alpha(fix_alpha) {}
    bool operator<(BitmapCacheKey const& other) const;
};
}
