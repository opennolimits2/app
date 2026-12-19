#pragma once

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/image_proxy.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>

namespace engine::gui {
struct AbstractPreviewImageManager : RefObject {
    virtual IntrusivePointer<ImageProxy> load(std::int32_t width, std::int32_t height, FilePath const& path, RefObject* loader) = 0;
    virtual bool take_results_available() = 0;
    virtual void flush() = 0;
    virtual void set_active(bool enabled) = 0;
    virtual void clear_tasks(bool failed_only) = 0;
};
}
