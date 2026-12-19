#include "engine/gui/preview_image_manager_impl.hpp"

#include "engine/gui/gui_preview_image_manager.hpp"
#include "engine/gui/preview_image_manager_image_proxy.hpp"
#include "engine/gui/preview_task.hpp"
#include "engine/job_state.hpp"
#include "engine/mutex_scope.hpp"
#include "engine/scalar_math.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>

namespace engine::gui {
namespace {
constexpr std::uint64_t MAXIMUM_LOADING_LIMIT = 10000;

constexpr std::int32_t MAXIMUM_PROCESSOR_COUNT = 0x11;

constexpr std::int32_t MINIMUM_PROCESSOR_COUNT = 2;
}

PreviewImageManagerImpl::PreviewImageManagerImpl(std::uint64_t maximum_count) {
    auto const limited = maximum_count < MAXIMUM_LOADING_LIMIT ? maximum_count : MAXIMUM_LOADING_LIMIT;
    maximum_loading_count = maximum_count != 0 ? limited : 1;
    tasks.resize(maximum_loading_count);
}

void PreviewImageManagerImpl::stop_threads() {
    if (thread_count == 0) {
        return;
    }
    std::atomic_ref{running}.store(false, std::memory_order_release);
    for (std::size_t index = 0; index < thread_count; ++index) {
        threads[index]->join();
        threads[index].reset();
    }
    thread_count = 0;
}

PreviewImageManagerImpl::~PreviewImageManagerImpl() {
    stop_threads();
    for (auto index = proxies.size(); index-- > 0;) {
        proxies[index]->manager = nullptr;
    }
}

void PreviewImageManagerImpl::purge_released_proxies() {
    for (auto index = proxies.size(); index-- > 0;) {
        auto* const proxy = proxies[index].get();
        if (std::atomic_ref{proxy->reference_count}.load(std::memory_order_acquire) != 1) {
            continue;
        }
        proxy->manager = nullptr;
        if (index + 1 < proxies.size()) {
            proxies[index] = proxies.back();
        }
        proxies.pop_back();
    }
}

IntrusivePointer<ImageProxy> PreviewImageManagerImpl::load(std::int32_t width, std::int32_t height, FilePath const& path, RefObject* loader) {
    purge_released_proxies();
    auto* const created = new PreviewImageManagerImageProxy(this, {.width = width, .height = height}, path, loader);
    IntrusivePointer<ImageProxy> result{created};
    proxies.push_back(IntrusivePointer<PreviewImageManagerImageProxy>::retained(created));
    return result;
}

bool PreviewImageManagerImpl::take_results_available() {
    return std::atomic_ref{results_available}.exchange(false, std::memory_order_acq_rel);
}

void PreviewImageManagerImpl::flush() {
    MutexScope const guard{mutex};
    for (auto& task : tasks) {
        if (task.state == PreviewTaskState::queued) {
            task.reset();
        }
    }
}

void PreviewImageManagerImpl::clear_tasks(bool failed_only) {
    MutexScope const guard{mutex};
    for (auto& task : tasks) {
        if (!failed_only || task.state == PreviewTaskState::failed) {
            task.reset();
        }
    }
}

void PreviewImageManagerImpl::set_active(bool enabled) {
    if (enabled) {
        if (thread_count == 0) {
            start_threads();
        }
        return;
    }
    stop_threads();
}

void PreviewImageManagerImpl::start_threads() {
    if (thread_count != 0) {
        return;
    }
    auto const processors = static_cast<std::int32_t>(System::processor_information(ProcessorInformation::logical_processor_count));
    auto const limited = processors < MAXIMUM_PROCESSOR_COUNT ? processors : MAXIMUM_PROCESSOR_COUNT;
    auto const count = limited > MINIMUM_PROCESSOR_COUNT ? limited : MINIMUM_PROCESSOR_COUNT;
    thread_count = static_cast<std::uint8_t>(count - 1);
    std::atomic_ref{running}.store(true, std::memory_order_release);
    for (std::size_t index = 0; index < thread_count; ++index) {
        threads[index] = std::make_unique<Thread>([this] { worker(); });
        auto* const created = threads[index].get();
        created->set_priority(processors == 1 && index == 0 ? ThreadPriority::lowest : ThreadPriority::low);
        created->start();
    }
}

void PreviewImageManagerImpl::request(PreviewTask& wanted) {
    PreviewTask similar;
    {
        MutexScope const guard{mutex};
        if (!tasks.empty()) {
            auto const wanted_total = wrapped_sum(wanted.width, wanted.height);
            auto best = tasks.end();
            auto best_difference = std::numeric_limits<std::int32_t>::max();
            for (auto candidate = tasks.begin(); candidate != tasks.end(); ++candidate) {
                if (candidate->bitmap == nullptr || candidate->state != PreviewTaskState::loaded) {
                    continue;
                }
                if (candidate->path.text != wanted.path.text || candidate->loader != wanted.loader) {
                    continue;
                }
                auto const difference = wrapped_absolute(wrapped_sum(wrapped_difference(candidate->width, wanted_total), candidate->height));
                if (difference < best_difference) {
                    best_difference = difference;
                    best = candidate;
                }
            }
            if (best != tasks.end()) {
                similar = *best;
                tasks.erase(best);
                tasks.push_back(similar);
            }
        }
        auto const exact = std::find_if(tasks.begin(), tasks.end(), [&](PreviewTask const& task) { return task.is_same_request(wanted); });
        if (exact != tasks.end()) {
            wanted = *exact;
            auto const moved = *exact;
            tasks.erase(exact);
            tasks.push_back(moved);
        } else {
            if (!tasks.empty()) {
                auto evicted = std::find_if(tasks.begin(), tasks.end(), [](PreviewTask const& task) {
                    return task.state == PreviewTaskState::empty || task.state == PreviewTaskState::failed;
                });
                if (evicted == tasks.end()) {
                    evicted = tasks.begin();
                }
                tasks.erase(evicted);
            }
            tasks.push_back(wanted);
            auto& added = tasks.back();
            added.state = PreviewTaskState::queued;
            added.bitmap.reset();
            added.text.clear();
        }
    }
    if (wanted.bitmap == nullptr && similar.bitmap != nullptr) {
        auto const width = wanted.width;
        auto const height = wanted.height;
        wanted = similar;
        wanted.width = width;
        wanted.height = height;
    }
}

void PreviewImageManagerImpl::worker() {
    PreviewTask current;
    while (std::atomic_ref{running}.load(std::memory_order_acquire)) {
        mutex.lock();
        auto const queued = std::find_if(tasks.rbegin(), tasks.rend(), [](PreviewTask const& task) { return task.state == PreviewTaskState::queued; });
        if (queued == tasks.rend()) {
            mutex.unlock();
            System::sleep(5);
            continue;
        }
        queued->state = PreviewTaskState::loading;
        current = *queued;
        mutex.unlock();
        current.load_preview();
        mutex.lock();
        auto const target = std::find_if(tasks.rbegin(), tasks.rend(), [&](PreviewTask const& task) {
            return task.bitmap == nullptr && task.is_same_request(current);
        });
        if (target != tasks.rend()) {
            *target = current;
            mutex.unlock();
            std::atomic_ref{results_available}.store(true, std::memory_order_release);
        } else {
            mutex.unlock();
        }
        System::sleep(1);
    }
}
}
