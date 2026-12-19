#pragma once

#include "engine/bitmap.hpp"
#include "engine/coverage_program_slot.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/main_view.hpp"
#include "engine/renderer.hpp"
#include "engine/smaa_manager.hpp"
#include "engine/texture.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace engine {
struct CoverageBufferHelper {
    gui::Size grid_size;
    gui::Size reduced_size;
    gui::Size source_size;
    std::int32_t current_slot = 0;
    std::array<CoverageProgramSlot, 3> programs{};
    std::shared_ptr<Shader> render_state;
    IntrusivePointer<FrameBuffer> frame_buffer;
    void* coverage_cells = nullptr;
    std::array<float, 2> inverse_source_size{};

    static std::unique_ptr<CoverageBufferHelper> create(JobState& job, gui::Size const* size, gui::Size const* render_size);
    ~CoverageBufferHelper();
    CoverageBufferHelper* reset();
    float const* read_coverage(RendererContext* context, Matrix4x3rm<float>* transformation);
    void render(RendererContext* context, std::shared_ptr<Texture> const* depth_texture,ViewState* view_state, Vector4<float> const* parameters);
};
}
