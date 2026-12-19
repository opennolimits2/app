#include "engine/renderer_context.hpp"

#include "engine/allege.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/light_group.hpp"
#include "engine/log_function.hpp"
#include "engine/material_shader.hpp"
#include "engine/program_environment.hpp"
#include "engine/ref_object.hpp"
#include "engine/render_queue.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_light_state.hpp"
#include "engine/shader.hpp"
#include "engine/shader_execution.hpp"
#include "engine/texture.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

IntrusivePointer<RefObject> RendererContext::retained_render_target() {
    return IntrusivePointer<RefObject>::retained(get_render_target());
}

ViewportRectangle current_viewport(RendererContext*) {
    return viewport_cache();
}

void RendererContext::store_viewport_state(BackBufferSize const* size, ViewportRectangle const* rectangle) {
    auto& window = window_viewport();
    if (viewport_y_flipped()) {
        auto const height = rectangle->height;
        window.x = rectangle->x;
        window.y = size->height - (rectangle->y + height);
        window.width = rectangle->width;
        window.height = height;
    } else {
        window = *rectangle;
    }
    auto& stored_size = viewport_state_size();
    auto& stored_rectangle = viewport_state_rectangle();
    if (stored_size.width == size->width && stored_size.height == size->height && stored_rectangle.x == rectangle->x &&
        stored_rectangle.y == rectangle->y && stored_rectangle.width == rectangle->width && stored_rectangle.height == rectangle->height) {
        return;
    }
    stored_size = *size;
    stored_rectangle = *rectangle;
    engine::screen_texture_parameters_dirty = true;
}

void RendererContext::apply_settings() {}

void RendererContext::insert_marker(char const*) const {}

void RendererContext::make_current() {}

void RendererContext::unused_slot_twenty_three() {}

void RendererContext::unused_slot_twenty_four() {}

void RendererContext::done_current() {}

RendererContext* RendererContext::acquire(Renderer* renderer, bool* locked) {
    bool needs_lock = false;
    auto* context = renderer->get_context(&needs_lock);
    std::atomic_ref{context->use_count}.fetch_add(1);
    *locked = needs_lock;
    if (needs_lock) {
        context->lock();
    }
    return context;
}

void RendererContext::release(bool locked) {
    std::atomic_ref{use_count}.fetch_sub(1);
    if (locked) {
        unlock();
    }
}

std::uint32_t RendererContext::unlock_completely() {
    auto const count = lock_count;
    for (auto remaining = count; remaining != 0; --remaining) {
        unlock();
    }
    return count;
}

void RendererContext::relock(std::uint32_t count) {
    for (auto remaining = count; remaining != 0; --remaining) {
        lock();
    }
}

bool RendererContext::validate_viewport(ViewportRectangle const* rectangle, BackBufferSize* size) const {
    auto const* target = get_render_target();
    auto const target_size = target != nullptr ? BackBufferSize{.width = target->width, .height = target->height}
                                               : back_buffer_size();
    *size = target_size;
    auto const x = rectangle->x;
    auto const y = rectangle->y;
    if (x >= 0 && y >= 0 && rectangle->width + x <= target_size.width && rectangle->height + y <= target_size.height) {
        return true;
    }
    auto const width = rectangle->width;
    auto const height = rectangle->height;
    auto const has_target = get_render_target() != nullptr;
    log_at_level(LogLevel::warning)("Internal Error: Invalid viewport: %d %d %d %d (%d %d) (%d)\n", x, y, width, height,
                                        target_size.width, target_size.height, has_target);
    return false;
}

void RendererContext::unbind_render_target_textures(FrameBuffer const* target) const {
    if (target == nullptr) {
        return;
    }
    for (auto const& attachment : target->textures) {
        if (attachment != nullptr) {
            attachment->unbind_from_texture_units(this);
        }
    }
}

namespace {
RendererLight const* current_lights_end = nullptr;

constexpr std::size_t SHADOW_MAP_TEXTURE_SLOT = 13;

constexpr std::size_t LIGHT_COOKIE_TEXTURE_SLOT = 14;

constexpr std::uint32_t LAST_SHADOW_MAP_TEXTURE_SLOT = 0x3e;

bool is_current_light_within(std::vector<RendererLight> const& lights, std::int32_t count) {
    auto const* const light = current_lights()[0];
    return light >= lights.data() && light < lights.data() + count;
}

void bind_spot_shadow_map(RendererLight const& light) {
    auto const slot = static_cast<std::uint32_t>(light.texture_slot_index);
    if (slot > LAST_SHADOW_MAP_TEXTURE_SLOT) {
        return;
    }
    auto& references = RendererLightState::instance().global_textures;
    auto const& shadow_map = references[slot];
    references[SHADOW_MAP_TEXTURE_SLOT] = shadow_map;
    auto const* const texture = static_cast<Texture const*>(shadow_map.get());
    mutable_soft_shadow_resolution() = texture != nullptr ? texture->size.width : 0;
}

void bind_light_cookie(RendererLight const& light) {
    RendererLightState::instance().global_textures[LIGHT_COOKIE_TEXTURE_SLOT] = light.texture;
}

template <typename Setup>
std::uint64_t render_per_light(RendererContext* context, Shader const* shader, ShaderSetupPass const* pass,
                               std::vector<RendererLight> const& lights, std::int32_t count, Setup setup) {
    if (count == 0) {
        return 0;
    }
    auto& current = current_lights();
    auto& end = current_lights_end;
    if (current[0] == &RendererLightState::instance().default_light) {
        auto const* const first = lights.data();
        end = first + count;
        current[0] = first;
        setup();
    }
    std::uint64_t drawn = 0;
    while (true) {
        drawn = context->render(shader, pass) + drawn;
        current[0] = current[0] + 1;
        if (current[0] == end) {
            break;
        }
        setup();
    }
    end = nullptr;
    current[0] = &RendererLightState::instance().default_light;
    return drawn;
}

std::uint64_t render_per_three_lights(RendererContext* context, Shader const* shader, ShaderSetupPass const* pass, std::int32_t count) {
    if (count == 0) {
        return 0;
    }
    auto& current = current_lights();
    auto& end = current_lights_end;
    auto const* const unlit = &RendererLightState::instance().default_light;
    if (current[0] == unlit) {
        auto const* const first = RendererLightState::instance().point_lights.data();
        end = first + count;
        current[0] = first;
        if (count >= 2) {
            current[1] = first + 1;
            if (count != 2) {
                current[2] = first + 2;
            }
        }
    }
    std::uint64_t drawn = 0;
    while (true) {
        drawn = context->render(shader, pass) + drawn;
        auto const* const next = current[0] + 3;
        current[0] = next;
        if (next >= end) {
            break;
        }
        current[1] = next + 1;
        if (next + 1 == end) {
            current[1] = unlit;
            current[2] = unlit;
        } else {
            current[2] = next + 2 == end ? unlit : next + 2;
        }
    }
    end = nullptr;
    current[0] = unlit;
    current[1] = unlit;
    current[2] = unlit;
    return drawn;
}
}

std::uint64_t RendererContext::render_pass_for_lights(Shader const* shader, ShaderSetupPass const* pass) {
    auto const& counts = active_light_counts;
    switch (static_cast<PassLightType>(pass->light_type)) {
    case PassLightType::light:
        return render_per_light(this, shader, pass, RendererLightState::instance().point_lights, counts[static_cast<std::size_t>(LightGroup::point)], [] {});
    case PassLightType::three_lights:
        return render_per_three_lights(this, shader, pass, counts[static_cast<std::size_t>(LightGroup::point)]);
    case PassLightType::spot_shadow_light:
        return render_per_light(this, shader, pass, RendererLightState::instance().spot_shadow_lights, counts[static_cast<std::size_t>(LightGroup::spot_shadow)], [] {
            ASSERT(is_current_light_within(RendererLightState::instance().spot_shadow_lights, active_light_counts[static_cast<std::size_t>(LightGroup::spot_shadow)]));
            bind_spot_shadow_map(*current_lights()[0]);
        });
    case PassLightType::spot_cookie_light:
        return render_per_light(this, shader, pass, RendererLightState::instance().spot_cookie_lights, counts[static_cast<std::size_t>(LightGroup::spot_cookie)], [] {
            ASSERT(is_current_light_within(RendererLightState::instance().spot_cookie_lights, active_light_counts[static_cast<std::size_t>(LightGroup::spot_cookie)]));
            bind_light_cookie(*current_lights()[0]);
        });
    case PassLightType::spot_shadow_cookie_light:
        return render_per_light(this, shader, pass, RendererLightState::instance().spot_shadow_cookie_lights, counts[static_cast<std::size_t>(LightGroup::spot_shadow_cookie)], [] {
            ASSERT(is_current_light_within(RendererLightState::instance().spot_shadow_cookie_lights,
                                           active_light_counts[static_cast<std::size_t>(LightGroup::spot_shadow_cookie)]));
            auto const& light = *current_lights()[0];
            bind_spot_shadow_map(light);
            bind_light_cookie(light);
        });
    default:
        return render(shader, pass);
    }
}

std::uint64_t RendererContext::render_shader_passes(Shader const* shader) {
    std::uint64_t drawn = 0;
    for (auto const& pass : shader->setup.passes) {
        if ((pass.state_flags & render_target_attachment_bits) != pass.pass_flags) {
            continue;
        }
        drawn = render_pass_for_lights(shader, &pass) + drawn;
    }
    return drawn;
}
}
