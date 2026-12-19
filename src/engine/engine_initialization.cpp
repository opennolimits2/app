#include "engine/engine_initialization.hpp"

#include "engine/allege.hpp"
#include "engine/background_job.hpp"
#include "engine/color.hpp"
#include "engine/console.hpp"
#include "engine/console_front_end.hpp"
#include "engine/engine.hpp"
#include "engine/engine_option.hpp"
#include "engine/entity_extra_data.hpp"
#include "engine/entity_parameters.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/file_system_manager.hpp"
#include "engine/gui/gui_modal.hpp"
#include "engine/noise.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/parallel.hpp"
#include "engine/perspective_shadow_map_manager.hpp"
#include "engine/renderer.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/shadow_reset.hpp"
#include "engine/system.hpp"
#include "engine/thread.hpp"
#include "engine/time_service.hpp"
#include "engine/waveform.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

namespace {

constexpr std::int32_t CONSOLE_LINE_CAPACITY = 1000;

}

RefObject* get_render_scene() {
    return parallel_transparent_processing->render_scene;
}

void set_render_scene(RefObject* scene) {
    parallel_transparent_processing->render_scene = scene;
}

std::int32_t initialize_engine(EngineInitParameters const* parameters) {
    auto& stored = EngineInitParameters::instance();
    stored.application_name = parameters->application_name;
    stored.application_identifier = parameters->application_identifier;
    stored.fatal_error_title = parameters->fatal_error_title;
    stored.version = parameters->version;
    stored.arguments = parameters->arguments;
    stored.minimum_octree_node_extent = parameters->minimum_octree_node_extent;
    stored.world_half_extents = parameters->world_half_extents;
    stored.clipped_view_distance = parameters->clipped_view_distance;
    stored.sound_layer_enabled = parameters->sound_layer_enabled;
    stored.developer_mode = parameters->developer_mode;
    stored.vertex_cache_size = parameters->vertex_cache_size;
    parallel_transparent_processing = std::make_unique<ParallelTransparentProcessing>();
    console_front_ends().clear();
    auto& queues = transparent_processing_queues();
    queues.pending.clear();
    queues.processing.clear();
    console_instance.reset();
    queues.test_parameters = {};
    scene_octree() = nullptr;
    secondary_octree() = nullptr;
    light_octree_storage().reset();
    octrees().clear();
    nested_event_loop_depth = 0;
    in_render = false;
    engine_time().reset();
    minimum_octree_node_extent = parameters->minimum_octree_node_extent;
    auto const& half_extents = parameters->world_half_extents;
    world_bounds() = {
        .minimum = {.x = -half_extents.x, .y = -half_extents.y, .z = -half_extents.z},
        .maximum = half_extents,
    };
    auto& registered = entities();
    registered.clear();
    registered.emplace_back();
    entities_size = registered.size();
    ASSERT(entities_size == 1);
    for (auto& slots : entity_extra_data_slots()) {
        slots.clear();
    }
    tick_entities_registry().clear();
    parallel_tick_entities_registry().clear();
    ticking_entities = false;
    render_state_switch_registry().clear();
    entity_parameters_free_lists() = {};
    free_entity_slots = 0;
    auto const initialized =
        System::initialize(parameters->arguments != nullptr ? *parameters->arguments : std::vector<std::string>{});
    if (!initialized) {
        return -1;
    }
    engine_thread_count = static_cast<std::int32_t>(System::processor_information(ProcessorInformation::physical_processor_count));
    default_dispatches_with_priority = System::processor_information(ProcessorInformation::has_performance_levels) != 0;
    start_parallel_workers(static_cast<std::int32_t>(System::processor_information(ProcessorInformation::logical_processor_count)), ThreadPriority::normal);
    initialize_noise_tables();
    initialize_color_tables();
    initialize_waveform_tables();
    if (Renderer::owned_instance() != nullptr) {
        Renderer::owned_instance().reset();
        ASSERT(Renderer::instance() == nullptr);
    }
    System::locate_application(application_directory(), executable_directory());
    if (!parameters->application_directory.text.empty()) {
        application_directory().assign(parameters->application_directory);
    }
    auto& mutex = console_mutex();
    mutex.lock();
    try {
        console_instance.reset(new Console(CONSOLE_LINE_CAPACITY));
    } catch (...) {
        mutex.unlock();
        throw;
    }
    mutex.unlock();
    auto& manager = FileSystemManager::instance_slot();
    manager = std::make_unique<FileSystemManager>(true);
    manager->add_normal_file_system("base", application_directory(), FilePath());
    if (auto* const shadows = PerspectiveShadowMapManager::instance(); shadows != nullptr) {
        shadows->invalidate_caches();
    }
    start_background_jobs();
    return 0;
}

TransparentProcessingQueues& transparent_processing_queues() {
    static TransparentProcessingQueues queues;
    return queues;
}

std::array<double, 8>& engine_test_parameters() {
    return transparent_processing_queues().test_parameters;
}

TimeService& engine_time() {
    static TimeService time;
    return time;
}

WorldBounds& world_bounds() {
    static WorldBounds bounds;
    return bounds;
}

}
