#include "nolimits/main.hpp"

#include "engine/gui/gui.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "nolimits/renderer_objects.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
namespace {
constexpr std::uint64_t FULL_STEP_COUNT = 4;

constexpr std::uint64_t QUICK_STEP_COUNT = 2;
}

void MainContext::clear_spot_volume_helper() {
    park_loaded_listener.reset();
}

void MainContext::create_spot_volume_helper(engine::JobState&) {
    park_loaded_listener = std::make_unique<ParkLoadedListener>();
}

void MainContext::update_light_shafts(bool full, bool) {
    engine::JobState job;
    if (!full) {
        auto step = job.begin_progress_step(QUICK_STEP_COUNT);
        step.set(1, nullptr);
        clear_spot_volume_helper();
        step.set(1, nullptr);
        create_spot_volume_helper(job);
        return;
    }
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    engine::set_job_status(job, "Updating Light Shaft Quality", engine::JobStatusStyle::plain);
    auto step = job.begin_progress_step(FULL_STEP_COUNT);
    step.set(1, nullptr);
    clear_spot_volume_helper();
    step.set(1, nullptr);
    create_spot_volume_helper(job);
    step.set(2, nullptr);
    park_loaded_listener->park_loaded(job, nullptr);
}

MainContext::~MainContext() {
    auto& shaders = global_material_shaders;
    shaders.clear_forward_alpha_shader.reset();
    shaders.copy_depth_shader.reset();
    shaders.test_texture_shader.reset();
    park_loaded_listener.reset();
}

void MainContext::release_global_material_shaders() {
    auto& shaders = global_material_shaders;
    shaders.test_texture_shader.reset();
    shaders.copy_depth_shader.reset();
    shaders.clear_forward_alpha_shader.reset();
}
}
