#include "engine/gui/preview_image_manager_image_proxy.hpp"

#include "engine/gui/gui_preview_image_manager.hpp"
#include "engine/gui/preview_image_manager_impl.hpp"
#include "engine/gui/preview_task.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <functional>

namespace engine::gui {
PreviewImageManagerImageProxy::PreviewImageManagerImageProxy(PreviewImageManagerImpl* owner, BitmapSize requested_size, FilePath const& file_path,
                                                             RefObject* preview_loader)
    : manager(owner), loader(IntrusivePointer<RefObject>::retained(preview_loader)), path(file_path), size(requested_size) {}

PreviewImageManagerImageProxy::~PreviewImageManagerImageProxy() = default;

Size PreviewImageManagerImageProxy::image_size() const {
    return {.width = size.width, .height = size.height};
}

PreviewTask PreviewImageManagerImageProxy::request_task() const {
    PreviewTask task;
    task.width = size.width;
    task.height = size.height;
    task.path = path;
    task.loader = loader;
    return task;
}

IntrusivePointer<engine::Bitmap> PreviewImageManagerImageProxy::bitmap() {
    if (failed || manager == nullptr) {
        return {};
    }
    auto task = request_task();
    manager->request(task);
    return task.bitmap;
}

char const* PreviewImageManagerImageProxy::text() const {
    return text_storage.c_str();
}

void PreviewImageManagerImageProxy::update() {
    if (failed || resolved) {
        return;
    }
    if (manager == nullptr) {
        failed = false;
        return;
    }
    auto task = request_task();
    manager->request(task);
    failed = task.state == PreviewTaskState::failed;
    if (task.bitmap != nullptr) {
        text_storage = task.text;
        resolved = true;
    }
}
}
