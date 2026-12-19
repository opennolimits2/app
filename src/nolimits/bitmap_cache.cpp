#include "nolimits/bitmap_cache.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/system.hpp"
#include "nolimits/bitmap_cache_key.hpp"
#include "nolimits/cached_reference.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/user_interface.hpp"

#include <map>
#include <utility>
#include <vector>

namespace nolimits {
engine::IntrusivePointer<engine::RefObject> BitmapCache::cached_bitmap(engine::JobState* job, engine::FilePath const* path, bool fix_alpha) {
    BitmapCacheKey const key(*path, fix_alpha);
    if (auto const found = bitmaps.find(key); found != bitmaps.end()) {
        return found->second.object;
    }
    auto loaded = engine::gui::load_gui_bitmap(*job, *path, fix_alpha);
    engine::IntrusivePointer<engine::RefObject> result{static_cast<engine::RefObject*>(loaded.release_ownership())};
    bitmaps.emplace(key, CachedReference{.object = result});
    return result;
}

engine::IntrusivePointer<engine::RefObject> BitmapCache::cached_scaled_bitmap(engine::Bitmap* source, engine::gui::Size const* size) {
    engine::IntrusivePointer<engine::RefObject> result;
    if (size->width < 1 || source == nullptr || size->height < 1) {
        return result;
    }
    auto* const source_object = source;
    std::map<CachedReference, std::vector<CachedReference>>::iterator found;
    {
        CachedReference const lookup{.object = engine::IntrusivePointer<engine::RefObject>::retained(source_object)};
        found = scaled_bitmaps.find(lookup);
    }
    if (found != scaled_bitmaps.end()) {
        for (auto const& candidate : found->second) {
            auto const* cached = static_cast<engine::Bitmap const*>(candidate.object.get());
            if (size->width == cached->size.width && size->height == cached->size.height) {
                result = candidate.object;
                return result;
            }
        }
    }
    auto scaled = engine::gui::scale_gui_bitmap(source, size);
    result.reset(static_cast<engine::RefObject*>(scaled.release_ownership()));
    if (found != scaled_bitmaps.end()) {
        found->second.push_back(CachedReference{.object = result});
        return result;
    }
    std::vector<CachedReference> created;
    created.push_back(CachedReference{.object = result});
    scaled_bitmaps.emplace(CachedReference{.object = engine::IntrusivePointer<engine::RefObject>::retained(source_object)}, std::move(created));
    return result;
}
}
