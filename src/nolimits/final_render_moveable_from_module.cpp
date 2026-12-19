#include "nolimits/final_render_moveable_from_module.hpp"

#include "engine/job_progress_step.hpp"
#include "engine/program_environment.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/final_render_catwalk_support.hpp"
#include "nolimits/final_render_module.hpp"
#include "nolimits/final_render_module_element.hpp"
#include "nolimits/final_render_moveable_from_module_create_interface.hpp"
#include "nolimits/final_render_moveable_object.hpp"
#include "nolimits/final_render_object_create_element_interface.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/support_beams_build.hpp"
#include "nolimits/support_footer.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
FinalRenderMoveableFromModule::~FinalRenderMoveableFromModule() = default;

void FinalRenderMoveableFromModule::render(engine::ViewState const* view, std::int32_t level_of_detail) {
    elements.data()[level_of_detail].render_moveable(this, *view);
}

FinalRenderMoveableFromModule::FinalRenderMoveableFromModule(engine::JobState* job_state, FinalRenderModule const* module, PathTable* table) {
    level_of_detail_count = module->level_count;
    for (std::size_t index = 0; static_cast<std::int64_t>(index) < level_of_detail_count; ++index) {
        level_of_detail_distances[index] = module->level_of_detail_distances[index];
        elements[index].attach_lod_mesh(job_state, &module->levels[index], table, false);
    }
    FinalRenderMoveableFromModuleCreateInterface create_interface(this);
    build_and_apply_instanced_model(job_state, &create_interface);
    set_render_layers(module->render_layers);
    if (module->tinted) {
        apply_support_tint(this);
    }
}
}
