#include "engine/frame_render_helper.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/background_job.hpp"
#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/color.hpp"
#include "engine/csv_helper.hpp"
#include "engine/dynamic_clouds_object.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/engine_option.hpp"
#include "engine/engine_textures.hpp"
#include "engine/entity.hpp"
#include "engine/env_param.hpp"
#include "engine/environment_state.hpp"
#include "engine/file_path.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/locale_scope.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/material_shader.hpp"
#include "engine/partial_texture.hpp"
#include "engine/render_options.hpp"
#include "engine/render_pass.hpp"
#include "engine/render_pass_creation.hpp"
#include "engine/render_program_env_params.hpp"
#include "engine/render_program_environment.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_shader_conversion.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shader_core.hpp"
#include "engine/shader_defines.hpp"
#include "engine/shader_program.hpp"
#include "engine/shared_resource.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"
#include "engine/texture.hpp"
#include "engine/texture_binding.hpp"
#include "engine/universal_render_program.hpp"
#include "engine/vertex_attribute_arrays.hpp"
#include "engine/vertex_format.hpp"
#include "engine/water_bump_compute_job.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace engine {
FrameRenderHelper::FrameRenderHelper() {
    data.reset(new engine::ProceduralWaterBumpHelper::Impl());
}

FrameRenderHelper::~FrameRenderHelper() {
    if (auto& instance = frame_render_helper(); instance.expired()) {
        instance.reset();
    }
}

std::shared_ptr<engine::Texture> const& FrameRenderHelper::bump_texture() const {
    return data->bump_texture;
}

engine::NormalMapChannels FrameRenderHelper::normal_map_channels() const {
    return data->normal_map_channels;
}

void FrameRenderHelper::run() {
    auto* const data = this->data.get();
    if (data->compute_running || !data->update_requested) {
        return;
    }
    data->update_requested = false;
    data->compute_job->enqueue(engine::BackgroundJobPriority::urgent);
    data->compute_running = true;
}
}
