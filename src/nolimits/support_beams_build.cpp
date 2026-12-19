#include "nolimits/support_beams_build.hpp"

#include "engine/allege.hpp"
#include "engine/job_progress_step.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_module.hpp"
#include "nolimits/final_render_moveable_from_module.hpp"
#include "nolimits/final_render_static_from_module.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_footer.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace nolimits {

bool support_beam_precedes(SupportBeam const* first, SupportBeam const* second) {
    if (first->type < second->type) {
        return true;
    }
    if (first->type != second->type) {
        return false;
    }
    if (first->group() < second->group()) {
        return true;
    }
    if (first->group() != second->group()) {
        return false;
    }
    if (first->cache_index < second->cache_index) {
        return true;
    }
    if (first->cache_index != second->cache_index) {
        return false;
    }
    if (first->render_layers() < second->render_layers()) {
        return true;
    }
    if (first->render_layers() != second->render_layers()) {
        return false;
    }
    if (has_flag(first->flags, SupportFlag::dims_tunnel)) {
        return false;
    }
    return has_flag(second->flags, SupportFlag::dims_tunnel);
}

void build_support_module_object(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table,
                                 FinalRenderModule const* module, NLCoaster* coaster) {
    if (coaster != nullptr && module->index != -1) {
        auto const index = static_cast<std::int64_t>(module->index);
        auto const& tracks = coaster->tracks;
        ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(index), tracks.size());
        engine::IntrusivePointer<FinalRenderMoveableFromModule> const object{new FinalRenderMoveableFromModule(job_state, module, table)};
        object->update_hierarchy(true, false, 0);
        tracks[index].host_object(object.get());
        return;
    }
    engine::IntrusivePointer<FinalRenderStaticFromModule> const object{new FinalRenderStaticFromModule(job_state, module, table)};
    append_to_render_entities(render_entities, object.get());
}

}
