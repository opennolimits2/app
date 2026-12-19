#include "nolimits/slot_build_base.hpp"

#include "engine/file_path.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/slot_module_lists.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_segment_build.hpp"
#include "nolimits/track_styles.hpp"

#include <algorithm>

namespace nolimits {
ModuleEntry& SlotBuildBase::add_eddy_brake_module() {
    engine::FilePath const path("base:data/coasterstyles/bandm/eddybrake");
    return add_module(path);
}

void SlotBuildBase::add_limiting_module() {
    engine::FilePath const path("schwcl_lim");
    add_module(path);
}

ModuleEntry& SlotBuildBase::add_module(engine::FilePath const& path) {
    auto& entry = module_lists.modules.emplace_back();
    entry.path.assign(path);
    return entry;
}

void SlotBuildBase::clear_lists() {
    module_lists.clear();
    modules_path.clear();
}

void SlotBuildBase::add_wooden_hardware(char const* text, float depth) {
    auto& transform = add_module(text).transform;
    transform.rows[0][0] = 1.0f;
    transform.rows[0][1] = 0.0f;
    transform.rows[0][2] = 0.0f;
    transform.rows[0][3] = 0.0f;
    transform.rows[1][0] = 0.0f;
    transform.rows[1][1] = 1.0f;
    transform.rows[1][2] = 0.0f;
    transform.rows[1][3] = -0.039074987f;
    transform.rows[2][0] = 0.0f;
    transform.rows[2][1] = 0.0f;
    transform.rows[2][2] = 1.0f;
    transform.rows[2][3] = depth;
}
}
