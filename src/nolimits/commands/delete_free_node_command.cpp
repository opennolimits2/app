#include "nolimits/commands/delete_free_node_command.hpp"

#include "engine/intrusive_pointer.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/add_beam_node_command.hpp"
#include "nolimits/commands/add_footer_node_command.hpp"
#include "nolimits/commands/add_free_node_command.hpp"
#include "nolimits/commands/change_beam_start_or_end_node_command.hpp"
#include "nolimits/commands/modify_beam_node_rel_pos_command.hpp"
#include "nolimits/commands/move_support_beam_node_between_beams_command.hpp"
#include "nolimits/park.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/support_flags.hpp"

#include <cstdint>

namespace nolimits {
DeleteFreeNodeCommand::DeleteFreeNodeCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_node_index)
    : ParkCommand(owner), coaster_index(new_coaster_index), node_index(new_node_index) {
    set_name("Delete Free Node");
}

DeleteFreeNodeCommand::~DeleteFreeNodeCommand() = default;

void DeleteFreeNodeCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    engine::Vector3<float> const position{.x = 0.0f, .y = 0.0f, .z = 0.0f};
    SupportFlag const flags{};
    supports->insert_free_node(node_index, position, flags);
    supports->free_nodes_pick_object->restore_pick_memento(memento.get());
    memento.reset();
    coaster->add_supports_changes();
}
}
