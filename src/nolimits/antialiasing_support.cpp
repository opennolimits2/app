#include "nolimits/main_application.hpp"

#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "nolimits/main.hpp"
#include "nolimits/settings.hpp"

#include <cstdint>

namespace nolimits {
namespace {

std::int32_t multisample_sample_count(AntialiasingMode mode) {
    if (mode == AntialiasingMode::msaa_2x) {
        return 2;
    }
    if (mode == AntialiasingMode::msaa_4x) {
        return 4;
    }
    return 8;
}

bool find_multisample_format(engine::Renderer* renderer, AntialiasingMode mode, std::uint8_t* format_index) {
    if (renderer == nullptr || !renderer->get_boolean(engine::RendererBoolean::multisample_textures) ||
        !renderer->get_boolean(engine::RendererBoolean::texture_fetch)) {
        return false;
    }
    std::int32_t format_count = 0;
    renderer->get_integer(engine::RendererInteger::multisample_mode_count, &format_count);
    if (format_count < 1) {
        return false;
    }
    auto const wanted = multisample_sample_count(mode);
    for (std::int32_t index = 0; index < format_count; ++index) {
        std::int32_t samples = index;
        renderer->get_integer(engine::RendererInteger::multisample_samples, &samples);
        if (samples == wanted) {
            if (format_index != nullptr) {
                *format_index = static_cast<std::uint8_t>(index);
            }
            return true;
        }
    }
    return false;
}

bool single_sample_supported(std::uint8_t* format_index) {
    if (format_index != nullptr) {
        *format_index = 0;
    }
    return true;
}
}

bool renderer_supports_antialiasing(engine::Renderer* renderer, AntialiasingMode mode, void* reason) {
    auto* const format_index = static_cast<std::uint8_t*>(reason);
    if (mode > AntialiasingMode::taa_and_smaa) {
        return false;
    }
    if (mode == AntialiasingMode::msaa_2x || mode == AntialiasingMode::msaa_4x || mode == AntialiasingMode::msaa_8x) {
        return find_multisample_format(renderer, mode, format_index);
    }
    if (mode != AntialiasingMode::off && mode != AntialiasingMode::smaa_1x && !engine::motion_vectors_supported()) {
        return false;
    }
    return single_sample_supported(format_index);
}
}
