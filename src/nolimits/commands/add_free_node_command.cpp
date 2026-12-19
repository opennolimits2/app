#include "nolimits/commands/add_free_node_command.hpp"

#include "engine/allege.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/supports.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
AddFreeNodeCommand::AddFreeNodeCommand(Park* owner, std::int32_t new_coaster_index, engine::Vector3<float> const* new_position,
                                           SupportFlag const* new_slot_bits, bool new_select)
    : ParkCommandWithIndex(owner), coaster_index(new_coaster_index), position(*new_position), slot_bits(*new_slot_bits), select(new_select) {
    set_name("Add Free Node");
}

bool AddFreeNodeCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    inserted_index = static_cast<std::int32_t>(supports->free_nodes.size());
    SupportFlag const flags = slot_bits;
    supports->add_free_support_node(position, &flags);
    if (select) {
        auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(inserted_index));
        auto const size = supports->free_nodes.size();
        ASSERT_VECTOR_INDEX(index, size);
        supports->free_nodes[index]->selected = true;
        select = false;
    }
    return true;
}

void AddFreeNodeCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    coaster->supports->remove_free_node_at(inserted_index);
}

std::int32_t AddFreeNodeCommand::inserted_element_index() const {
    return inserted_index;
}

engine::IntrusivePointer<NLCommand> AddFreeNodeCommand::create(Park* park, std::int32_t coaster_index, engine::Vector3<float> const* position,
                                                               SupportFlag const* slot_bits, bool select) {
    return engine::IntrusivePointer<NLCommand>{new AddFreeNodeCommand(park, coaster_index, position, slot_bits, select)};
}
}
