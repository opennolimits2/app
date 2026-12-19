#include "engine/engine_shutdown.hpp"
#include "engine/renderer.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/background_job.hpp"
#include "engine/console.hpp"
#include "engine/console_front_end.hpp"
#include "engine/engine.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/entity_extra_data.hpp"
#include "engine/entity_parameters.hpp"
#include "engine/fatal_error.hpp"
#include "engine/file_system_manager.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/mutex.hpp"
#include "engine/mutex_scope.hpp"
#include "engine/native_console_front_end.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/parallel.hpp"
#include "engine/shadow_reset.hpp"
#include "engine/sound_layer.hpp"
#include "engine/system.hpp"
#include "engine/time_service.hpp"
#include "engine/virtual_reality_device.hpp"

#include <memory>
#include <new>
#include <utility>

namespace engine {

void deinitialize_engine() {
    {
        JobState job;
        finish_background_jobs(job, true);
        prune_expired_weak_references(true);
    }
    wait_for_background_jobs(0x2710);
    if (head_mounted_display() != nullptr) {
        if (engine_virtual_reality_device() != nullptr) {
            log_leveled(LogLevel::detail, "%s", "deinitVRDevice\n");
            engine_virtual_reality_device().reset();
        }
        head_mounted_display() = nullptr;
    } else {
        engine_virtual_reality_device().reset();
    }
    stop_background_jobs();
    registered_occluders().clear();
    registered_occlusion_test_boxes().clear();
    Renderer::owned_instance().reset();
    ASSERT(Renderer::instance() == nullptr);
    if (auto* const processing = parallel_transparent_processing.get(); processing != nullptr) {
        for (auto& slot : processing->slots) {
            slot.reset();
        }
    }
    if (auto* const layer = SoundLayer::instance(); layer != nullptr) {
        layer->close();
        SoundLayer::instance_owner().reset();
    }
    if (auto* const console = native_console().get(); console != nullptr) {
        static_cast<NativeConsoleFrontEnd*>(console)->close();
        remove_console_front_end(native_console().get());
        native_console().reset();
    }
    console_front_ends().clear();
    FileSystemManager::instance_slot().reset();
    {
        MutexScope const scope(console_mutex());
        console_instance.reset();
    }
    engine_time().reset();
    stop_parallel_workers();
    System::deinitialize_platform();
    for (auto& free_list : entity_parameters_free_lists()) {
        free_list.clear();
    }
    for (auto& entity : entities()) {
        entity.release_ownership();
    }
    entities().clear();
    for (auto& slot : entity_extra_data_slots()) {
        slot.clear();
    }
    tick_entities_registry().clear();
    parallel_tick_entities_registry().clear();
    ticking_entities = false;
    entities_size = 0;
    free_entity_slots = 0;
    render_state_switch_registry().clear();
    if (auto* const processing = parallel_transparent_processing.get(); processing != nullptr) {
        processing->thread.reset();
        parallel_transparent_processing.reset();
    }
}

VirtualRealityDevice*& head_mounted_display() {
    static VirtualRealityDevice* display = nullptr;
    return display;
}

std::unique_ptr<VirtualRealityDevice>& engine_virtual_reality_device() {
    static std::unique_ptr<VirtualRealityDevice> device;
    return device;
}

}
