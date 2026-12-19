#pragma once

#include "engine/vector.hpp"

namespace engine {

struct DynamicDraw;
struct MoonEntity;
struct RendererContext;
struct SunEntity;
struct ViewState;

}

namespace nolimits {

struct SkyReference;

void prepare_sun_render(engine::SunEntity* sun, engine::ViewState* view_state, bool lens_flares_enabled);
void render_sun(engine::SunEntity* sun, engine::RendererContext* context, engine::ViewState* view_state);
void render_sun_lens_flares(engine::SunEntity* sun, engine::RendererContext* context, engine::ViewState* view_state);
void render_moon(engine::MoonEntity* moon, engine::RendererContext* context, engine::ViewState* view_state);

}
