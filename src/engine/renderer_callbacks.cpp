#include "engine/allege.hpp"
#include "engine/application_callback_handler.hpp"
#include "engine/engine_creation_parameters.hpp"
#include "engine/engine_option.hpp"
#include "engine/engine_shutdown.hpp"
#include "engine/gui/gui_material_pass.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/post_effect_render_states.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_options.hpp"
#include "engine/renderer.hpp"
#include "engine/smaa_lookup_textures.hpp"
#include "engine/virtual_reality_device.hpp"

#include <memory>

namespace engine {

void call_pre_destroy_callback() {
    log_leveled(LogLevel::detail, "%s", "Calling preDestroyCallback...\n");
    renderer_listener()->on_renderer_pre_destroy();
    log_leveled(LogLevel::detail, "%s", "...preDestroyCallback\n");
    PostEffectRenderStates::singleton().reset();
    SMAALookupTextures::singleton().reset();
    engine_shared_object().reset();
    engine_owned_instances.reset();
}

void call_post_create_callback(BackBufferSize const*, BackBufferSize const*) {
    auto* const renderer = Renderer::instance();
    auto const rgb10a2 = renderer->get_boolean(RendererBoolean::rgb10a2_render_targets);
    auto const compact = renderer->get_boolean(RendererBoolean::compact_deferred_formats);
    auto const compact_format = rgb10a2 ? PixelFormat::rgb10a2 : PixelFormat::rgba8;
    RenderOptions::instance().deferred_normal_format = compact ? compact_format : PixelFormat::rgba16_float;
    fill_sample_pattern_table();
    engine_owned_instances = std::make_unique<WeakReferenceList>();
    auto& shared_object = engine_shared_object();
    shared_object.reset();
    shared_object = std::make_shared<gui::GuiMaterialPass>();
    JobState creation_job;
    ASSERT(accept_engine_creation_parameters(shared_object.get(), &creation_job));
    if (auto* const display = head_mounted_display(); display != nullptr) {
        display->post_create();
    }
    log_leveled(LogLevel::detail, "%s", "Calling postCreateCallback...\n");
    renderer_listener()->on_renderer_ready();
    log_leveled(LogLevel::detail, "%s", "...postCreateCallback\n");
}

}
