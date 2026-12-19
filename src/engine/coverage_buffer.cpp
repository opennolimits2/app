#include "engine/aligned_memory.hpp"
#include "engine/coverage_buffer_helper.hpp"
#include "engine/coverage_program_slot.hpp"
#include "engine/csv_helper.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/file_path.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"

#include <array>
#include <memory>
#include <string>

namespace engine {
namespace {
void release_pixel_reader(CoverageProgramSlot& slot, RendererContext* context) {
    if (slot.pixel_reader == nullptr) {
        return;
    }
    if (slot.pixel_reader->start_read_result != StartReadResult::failure) {
        slot.pixel_reader->finish_read(context, false, nullptr);
    }
    slot.pixel_reader.reset();
}
}

CoverageProgramSlot::~CoverageProgramSlot() {
    bool locked = false;
    auto* const context = RendererContext::acquire(Renderer::instance(), &locked);
    release_pixel_reader(*this, context);
    camera = Matrix4x3rm<float>::identity();
    context->release(locked);
}

CoverageBufferHelper* CoverageBufferHelper::reset() {
    bool locked = false;
    auto* const context = RendererContext::acquire(Renderer::instance(), &locked);
    inverse_source_size = {};
    reduced_size = {};
    source_size = {};
    grid_size = {};
    current_slot = 0;
    for (auto& slot : programs) {
        release_pixel_reader(slot, context);
        slot.camera = Matrix4x3rm<float>::identity();
    }
    render_state.reset();
    frame_buffer.reset();
    if (coverage_cells != nullptr) {
        aligned_element_count(coverage_cells);
        free_aligned_elements(coverage_cells);
        coverage_cells = nullptr;
    }
    context->release(locked);
    return this;
}
}
