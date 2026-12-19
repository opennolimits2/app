#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/occlusion_query.hpp"
#include "engine/vector.hpp"
#include "nolimits/park_loaded_listener.hpp"
#include "nolimits/renderer_objects.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct OcclusionQueryPool {
    static constexpr std::size_t SLOT_COUNT = 4;
    static constexpr std::size_t MAXIMUM_HALOS = 50;

    std::shared_ptr<engine::Shader> occlusion_shader;
    std::array<std::array<std::unique_ptr<engine::OcclusionQuery>, MAXIMUM_HALOS>, SLOT_COUNT> halo_queries;
    std::array<std::vector<HaloLightCandidate>, SLOT_COUNT> halo_lights{};
    std::uint32_t current_slot = 0;

    OcclusionQueryPool() = default;
    OcclusionQueryPool(OcclusionQueryPool const&) = delete;
    OcclusionQueryPool& operator=(OcclusionQueryPool const&) = delete;
    ~OcclusionQueryPool();
    void collect_halo_lights(engine::ViewState const* view_state);
    void render_halo_tests(engine::RendererContext* context, engine::ViewState const* view_state);
    void release_renderer_objects();
    void create_renderer_objects(engine::JobState& job);
    void render_halo_occlusion_queries(engine::RendererContext* context, engine::ViewState* view_state, bool running);
};
}
