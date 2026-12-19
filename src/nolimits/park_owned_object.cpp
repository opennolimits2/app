#include "nolimits/park_owned_object.hpp"

#include "engine/bitmap_size.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/partial_texture.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_pass_creation.hpp"
#include "engine/renderer_context.hpp"
#include "engine/texture.hpp"
#include "nolimits/dynamic_day_sim.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/park_destruction.hpp"
#include "nolimits/park_environment.hpp"
#include "nolimits/park_frame.hpp"
#include "nolimits/sky_luminance_model.hpp"
#include "nolimits/sky_model.hpp"
#include "nolimits/sky_render.hpp"
#include "nolimits/weather.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <span>

namespace nolimits {
ParkOwnedObject::~ParkOwnedObject() {
    owned_state.reset();
}

void ParkOwnedObject::prepare_render(engine::RendererContext* context) {
    constexpr auto ROW_PITCH = static_cast<std::int32_t>(8 * sizeof(SkyAmbientSample));
    if (!textures_changed) {
        return;
    }
    textures_changed = false;
    auto* const mie_texture = first_shared.get();
    mie_texture->set_pixels(context, owned_state->mie_ambient.data(), ROW_PITCH, 0, -1);
    mie_texture->advance_texture_name();
    auto* const rayleigh_texture = second_shared.get();
    rayleigh_texture->set_pixels(context, owned_state->rayleigh_ambient.data(), ROW_PITCH, 0, -1);
    rayleigh_texture->advance_texture_name();
}

namespace {
constexpr std::int32_t LUMINANCE_TEXTURE_SIZE = 8;

constexpr engine::TextureFlag luminance_texture_flags = engine::TextureFlag::clamp_t;
}

ParkOwnedObject::ParkOwnedObject() {
    owned_state = std::make_unique<SkyLuminanceModel>(0.0024f);
    textures_changed = true;
    engine::BitmapSize const size = {.width = LUMINANCE_TEXTURE_SIZE, .height = LUMINANCE_TEXTURE_SIZE};
    auto first_flags = luminance_texture_flags;
    first_shared = engine::create_blank_texture(&size, engine::PixelFormat::rgba32_float, &first_flags);
    auto second_flags = luminance_texture_flags;
    second_shared = engine::create_blank_texture(&size, engine::PixelFormat::rgba32_float, &second_flags);
}

void ParkOwnedObject::compute_sky_parameters(std::span<engine::Vector4<float>, 8> parameters, bool underwater, float camera_height) {
    auto const computed = owned_state->environment_parameters(underwater, camera_height);
    parameters[0] = computed[0];
    parameters[1] = computed[2];
    parameters[2] = computed[1];
    parameters[3] = computed[3];
    parameters[4] = computed[4];
    parameters[5] = computed[5];
    parameters[6] = computed[6];
    parameters[7] = computed[7];
}
}
