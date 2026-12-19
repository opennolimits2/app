#include "nolimits/commands/deselect_vertex_command.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park.hpp"
#include "nolimits/track_vertex.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint32_t DESELECT_CHANGES = 0x40;
}

bool DeselectVertexCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const vertex = coaster->custom_track_at(custom_track_index)->vertex(vertex_index);
    auto const was_selected = vertex->pick_selected(0);
    if (was_selected != 0) {
        vertex->set_pick_selected(false, 0);
        coaster->add_changes(DESELECT_CHANGES);
    }
    return was_selected != 0;
}

void DeselectVertexCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    coaster->custom_track_at(custom_track_index)->vertex(vertex_index)->set_pick_selected(true, 0);
    coaster->add_changes(DESELECT_CHANGES);
}
}
