#pragma once

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/image_proxy.hpp"
#include "engine/gui/preview_task.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>
#include <string>

namespace engine::gui {
struct PreviewImageManagerImpl;

struct PreviewImageManagerImageProxy : ImageProxy {
    PreviewImageManagerImageProxy(PreviewImageManagerImpl* owner, BitmapSize requested_size, FilePath const& file_path, RefObject* preview_loader);
    ~PreviewImageManagerImageProxy() override;
    Size image_size() const override;
    IntrusivePointer<engine::Bitmap> bitmap() override;
    char const* text() const override;
    void update() override;

    PreviewImageManagerImpl* manager = nullptr;
    IntrusivePointer<RefObject> loader;
    FilePath path;
    std::string text_storage;
    BitmapSize size;
    bool failed = false;

private:
    PreviewTask request_task() const;
};
}
