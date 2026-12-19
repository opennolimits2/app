#pragma once

#include "engine/bitmap.hpp"
#include "engine/occlusion_query.hpp"
#include "engine/smaa_manager.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
struct HDRHelper {
    static constexpr std::size_t luminance_query_count = 16;

    std::shared_ptr<Shader> luminance_shader;
    std::array<std::unique_ptr<OcclusionQuery>, luminance_query_count> luminance_queries;
    std::array<std::uint64_t, luminance_query_count> luminance_query_results{};
    std::uint8_t luminance_queries_issued = 0;
    bool created = false;
    bool luminance_query_pending = false;

    HDRHelper();
    HDRHelper(HDRHelper const&) = delete;
    HDRHelper& operator=(HDRHelper const&) = delete;
    ~HDRHelper();
    void reset();
    bool create(JobState& job);
};

void update_hdr_exposure(HDRHelper* helper);
void render_hdr(HDRHelper* helper, RendererContext* context, MainView* view, gui::Rect const* viewport);
}
