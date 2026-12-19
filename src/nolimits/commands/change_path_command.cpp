#include "nolimits/commands/change_path_command.hpp"

#include "nolimits/park.hpp"
#include "nolimits/path_texture_selection.hpp"
#include "nolimits/paths.hpp"

#include <cstdint>

namespace nolimits {
ChangePathCommand::ChangePathCommand(Park* owner, PathData const& previous_data, PathData const& changed_data, std::int32_t changed_path_index)
    : ParkCommand(owner), old_data(previous_data), new_data(changed_data), path_index(changed_path_index) {
    set_name("Change Path");
}

engine::IntrusivePointer<NLCommand> ChangePathCommand::create(Park* owner, PathTextureSelection const* selection, std::int32_t path_index) {
    auto const& previous_data = *owner->path_collection()->path_data_at(path_index);
    auto changed_data = previous_data;
    changed_data.path_material_index = selection->texture_index;
    changed_data.curb_material_index = selection->curb_style;
    if (selection->change_width) {
        changed_data.width = selection->width_in_meters();
        changed_data.end_mode = selection->end_mode;
    }
    if (changed_data.path_material_index == previous_data.path_material_index && changed_data.curb_material_index == previous_data.curb_material_index &&
        changed_data.width == previous_data.width && changed_data.end_mode == previous_data.end_mode) {
        return {};
    }
    return engine::IntrusivePointer<NLCommand>{new ChangePathCommand(owner, previous_data, changed_data, path_index)};
}

void ChangePathCommand::replace_path(engine::JobState* job_state, PathData const* data) {
    auto* const paths = park->path_collection();
    paths->delete_path_entry(path_index);
    paths->add_path_entry(job_state, path_index, data);
    park->changes |= ParkChange::paths;
}

bool ChangePathCommand::execute(engine::JobState* job_state) {
    replace_path(job_state, &new_data);
    return true;
}

void ChangePathCommand::undo(engine::JobState* job_state) {
    replace_path(job_state, &old_data);
}
}
