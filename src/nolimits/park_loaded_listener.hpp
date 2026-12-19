#pragma once

#include "engine/flags.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/vector.hpp"
#include "nolimits/point_light_volume.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct JobState;
struct LightEntity;
struct MainView;
struct RefObject;
struct RendererContext;
struct Shader;
struct Texture;
struct ViewState;

}

namespace nolimits {

struct Main;
struct Park;

enum class SpotVolumeVariant {
    camera_inside = 1u << 0,
    shadow = 1u << 1,
    cookie = 1u << 2,
};

}

template <>
inline constexpr bool is_flag_enum<nolimits::SpotVolumeVariant> = true;

namespace nolimits {

struct ParkLoadedListener {
    static constexpr std::size_t light_bucket_count = 8;

    std::array<std::array<PointLightVolume, 8>, 2> volumes;
    std::shared_ptr<engine::Shader> blend_over_main_shader;
    std::shared_ptr<engine::Shader> compute_edge_texture_shader;
    std::shared_ptr<engine::Shader> occlusion_map_shader;
    std::array<std::shared_ptr<engine::Shader>, 2> god_ray_shaders;
    std::array<std::vector<engine::LightEntity*>, light_bucket_count> light_buckets;
    engine::LightEntity* sun_light = nullptr;
    bool shaders_created = false;

    void create_god_ray_shaders(engine::JobState& job);
    bool bucket_spot_lights(engine::ViewState const* view_state);
    void render_spot_light_volumes(float fog_density, engine::RendererContext* context, engine::ViewState* view_state,
                                   std::vector<engine::LightEntity*>* bucket, PointLightVolume const* volume, SpotVolumeVariant variant) const;
    void render_light_shafts_pass(engine::RendererContext* context, std::int32_t pass, std::shared_ptr<engine::Texture> const* texture,
                                  engine::gui::Rect const* viewport, engine::gui::Rect const* rectangle,
                                  engine::Vector4<float> const* source_parameters, engine::Vector4<float> const* color);
    void render_light_shafts_edges(engine::RendererContext* context, engine::MainView* view);
    void render_light_shafts_composite(engine::RendererContext* context, engine::MainView* view, engine::gui::Rect const* rectangle,
                                       engine::gui::Rect const* viewport);
    void render_light_effects(float fog_density, engine::RendererContext* context, Park* park, engine::MainView* view, engine::ViewState* view_state, Main* main);
    void render_spot_lights(engine::RendererContext* context, engine::ViewState* view_state, std::uint32_t pass, float fog_density);
    void park_loaded(engine::JobState& job, Park* park);
    void create_shaders(engine::JobState& job);
    void render_sun_shafts(engine::RendererContext* context, Park* park, engine::MainView* view, engine::ViewState* view_state, Main* main, engine::gui::Rect& rectangle);
};

}
