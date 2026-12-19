#include "nolimits/caustics_manager.hpp"

#include "engine/engine.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/texture_load_options.hpp"
#include "nolimits/main.hpp"
#include "nolimits/renderer_objects.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <list>
#include <string>

namespace nolimits {
namespace {
constexpr std::int32_t CAUSTICS_LAST_FRAME_INDEX = 32;
}

void CausticsManager::tick_in_parallel(engine::TickEntityData const* data) {
    if (data->paused || !data->last_step) {
        return;
    }
    auto const advanced = std::fmod(data->frame_time * 12.0f + phase, 32.0f);
    phase = advanced;
    auto const frame = static_cast<std::int32_t>(std::floor(advanced));
    frame_index = frame;
    next_frame_index = frame + 1 == CAUSTICS_LAST_FRAME_INDEX ? 0 : frame + 1;
    auto const fraction = advanced - static_cast<float>(static_cast<std::int32_t>(std::floor(advanced)));
    next_frame_weight = fraction;
    frame_weight = 1.0f - fraction;
}

namespace {
constexpr std::int32_t CAUSTICS_TEXTURE_COUNT = 32;

constexpr engine::TextureFlag caustics_texture_flags = engine::TextureFlag::mipmaps;

constexpr std::int32_t CAUSTICS_SINGLE_DIGIT_LIMIT = 10;

constexpr std::size_t CAUSTICS_TEXTURE_NAME_SIZE = 0x100;

engine::FilePath caustics_texture_path(std::string const& format, std::int32_t index) {
    std::array<char, CAUSTICS_TEXTURE_NAME_SIZE> name;
    std::snprintf(name.data(), name.size(), format.c_str(), index < CAUSTICS_SINGLE_DIGIT_LIMIT ? "0" : "", index);
    engine::FilePath path(name.data());
    return path;
}
}

CausticsManager::CausticsManager() {
    engine::register_tick_entity(this, true);
}

CausticsManager::~CausticsManager() {
    engine::unregister_tick_entity(this);
}

bool CausticsManager::load(engine::JobState& job) {
    for (auto& texture : frame_textures) {
        texture.reset();
    }
    next_frame_weight = 0;
    phase = 0;
    frame_index = 0;
    next_frame_index = 0;
    frame_weight = 0;
    auto const type = engine::RendererStaticFlags::instance().core_profile_context ? engine::PixelFormat::r8 : engine::PixelFormat::luminance8;
    std::string const format("base:data/textures/caustics/caust%s%d.png");
    for (std::int32_t index = 0; index < CAUSTICS_TEXTURE_COUNT; ++index) {
        auto const path = caustics_texture_path(format, index);
        auto flags = caustics_texture_flags;
        frame_textures[static_cast<std::size_t>(index)] = engine::load_texture(job, path, type, &flags, nullptr);
    }
    phase = 0;
    frame_index = 0;
    next_frame_index = 0;
    frame_weight = 1.0f;
    next_frame_weight = 0;
    return true;
}
}
