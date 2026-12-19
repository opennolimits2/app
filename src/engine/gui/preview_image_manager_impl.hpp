#pragma once

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/abstract_preview_image_manager.hpp"
#include "engine/gui/image_proxy.hpp"
#include "engine/gui/preview_image_manager_image_proxy.hpp"
#include "engine/gui/preview_task.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"
#include "engine/ref_object.hpp"
#include "engine/thread.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine::gui {
struct PreviewImageManagerImpl : AbstractPreviewImageManager {
    explicit PreviewImageManagerImpl(std::uint64_t maximum_count);
    ~PreviewImageManagerImpl() override;
    IntrusivePointer<ImageProxy> load(std::int32_t width, std::int32_t height, FilePath const& path, RefObject* loader) override;
    bool take_results_available() override;
    void flush() override;
    void set_active(bool enabled) override;
    void clear_tasks(bool failed_only) override;

    std::uint64_t maximum_loading_count = 0;
    std::vector<IntrusivePointer<PreviewImageManagerImageProxy>> proxies;
    std::vector<PreviewTask> tasks;
    std::array<std::unique_ptr<Thread>, 16> threads;
    std::uint8_t thread_count = 0;
    bool running = false;
    bool results_available = false;
    Mutex mutex;

    void start_threads();
    void worker();
    void request(PreviewTask& wanted);
    void purge_released_proxies();

private:
    void stop_threads();
};
}
