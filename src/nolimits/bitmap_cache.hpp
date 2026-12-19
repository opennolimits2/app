#pragma once

#include "engine/background_job.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/bitmap_loader.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/bitmap_cache_key.hpp"
#include "nolimits/cached_reference.hpp"

#include <map>
#include <vector>

namespace nolimits {
struct BitmapCache : engine::gui::BitmapLoader {
    engine::IntrusivePointer<engine::RefObject> cached_bitmap(engine::JobState* job, engine::FilePath const* path, bool fix_alpha) override;
    engine::IntrusivePointer<engine::RefObject> cached_scaled_bitmap(engine::Bitmap* source, engine::gui::Size const* size) override;

    std::map<BitmapCacheKey, CachedReference> bitmaps;
    std::map<CachedReference, std::vector<CachedReference>> scaled_bitmaps;
    void load_cached_bitmap(engine::JobState* job, engine::FilePath const* path, bool fix_alpha);
};
}
