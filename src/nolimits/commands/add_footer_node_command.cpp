#include "nolimits/commands/add_footer_node_command.hpp"

#include "engine/allege.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/supports.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
AddFooterNodeCommand::AddFooterNodeCommand(Park* owner, std::int32_t new_coaster_index, engine::Vector3<float> const* new_position,
                                               float new_rotation, float new_height_offset, FooterType new_base_style,
                                               FooterConnectionStyle new_connection_style, std::int32_t new_color, SupportFlag const* new_slot_bits,
                                               bool new_select)
    : ParkCommandWithIndex(owner),
      coaster_index(new_coaster_index),
      position(*new_position),
      rotation(new_rotation),
      height_offset(new_height_offset),
      slot_bits(*new_slot_bits),
      color(new_color),
      base_style(new_base_style),
      connection_style(new_connection_style),
      select(new_select) {
    set_name("Add Footer");
}

bool AddFooterNodeCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    inserted_index = static_cast<std::int32_t>(supports->footer_nodes.size());
    SupportFlag const flags = slot_bits;
    supports->add_footer_support_node(&position, base_style, connection_style, rotation, height_offset,
                                      static_cast<std::uint32_t>(color), &flags);
    if (select) {
        auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(inserted_index));
        auto const size = supports->footer_nodes.size();
        ASSERT_VECTOR_INDEX(index, size);
        supports->footer_nodes[index]->selected = true;
        select = false;
    }
    return true;
}

void AddFooterNodeCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    coaster->supports->remove_footer_node_at(inserted_index);
}

std::int32_t AddFooterNodeCommand::inserted_element_index() const {
    return inserted_index;
}

engine::IntrusivePointer<NLCommand> AddFooterNodeCommand::create(Park* park, std::int32_t coaster_index, engine::Vector3<float> const* position, float rotation,
                                                                 float height_offset, FooterType base_style, FooterConnectionStyle connection_style,
                                                                 std::int32_t color, SupportFlag const* slot_bits, bool select) {
    return engine::IntrusivePointer<NLCommand>{
        new AddFooterNodeCommand(park, coaster_index, position, rotation, height_offset, base_style, connection_style, color, slot_bits, select)};
}
}
