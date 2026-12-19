#include "nolimits/change_support_properties_command.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/editor_support_panels.hpp"
#include "nolimits/support_rail_connector.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
void SupportPropertiesEntry::undo_beam(SupportBeam* beam, bool& changed) const {
    auto const selected = changes;
    if ((selected & support_property_change::beam_type) != 0) {
        beam->type = previous.beam_type;
        changed = true;
    }
    if ((selected & support_property_change::BEAM_SIZE_X) != 0) {
        beam->size.x = previous.beam_size.x;
        changed = true;
    }
    if ((selected & support_property_change::BEAM_SIZE_Y) != 0) {
        beam->size.y = previous.beam_size.y;
        changed = true;
    }
    if ((selected & support_property_change::ABSOLUTE_ROLL) != 0) {
        beam->set_roll_mode_absolute(previous.absolute_roll);
        changed = true;
    }
    if ((selected & support_property_change::BEAM_ROTATION) != 0) {
        beam->set_roll(previous.beam_rotation);
        changed = true;
    }
    if ((selected & support_property_change::NO_START_CAP) != 0) {
        beam->flags = with_flag(beam->flags, SupportFlag::open_start_cap, previous.no_start_cap);
        changed = true;
    }
    if ((selected & support_property_change::NO_END_CAP) != 0) {
        beam->flags = with_flag(beam->flags, SupportFlag::open_end_cap, previous.no_end_cap);
        changed = true;
    }
    if ((selected & support_property_change::NO_CAPS_FOR_LODS) != 0) {
        beam->flags = with_flag(beam->flags, SupportFlag::open_caps_for_lods, previous.no_caps_for_lods);
        changed = true;
    }
    if ((selected & support_property_change::DISPLAY_SCREWS) != 0) {
        beam->flags = with_flag(beam->flags, SupportFlag::display_bolts, previous.display_screws);
        if (!previous.display_screws) {
            beam->deselect_beam_nodes();
        }
        changed = true;
    }
    if ((selected & support_property_change::beam_lod_priority) != 0) {
        beam->set_group(previous.beam_lod_priority);
        changed = true;
    }
    if ((selected & support_property_change::START_EXTENSION) != 0) {
        beam->start_extension = previous.start_extension;
        changed = true;
    }
    if ((selected & support_property_change::END_EXTENSION) != 0) {
        beam->end_extension = previous.end_extension;
        changed = true;
    }
    if ((selected & support_property_change::BEAM_OFFSET) != 0) {
        beam->set_offsets(previous.beam_offset, beam->offset.y, beam->start_height_offset, beam->end_height_offset);
        changed = true;
    }
    if ((selected & support_property_change::START_HEIGHT_OFFSET) != 0) {
        beam->set_offsets(beam->offset.x, beam->offset.y, previous.start_height_offset, beam->end_height_offset);
        changed = true;
    }
    if ((selected & support_property_change::END_HEIGHT_OFFSET) != 0) {
        beam->set_offsets(beam->offset.x, beam->offset.y, beam->start_height_offset, previous.end_height_offset);
        changed = true;
    }
    if ((selected & 0x10) != 0) {
        beam->color_index = previous.color;
        changed = true;
    }
    if ((selected & 0x8) != 0) {
        beam->set_properties(previous.color_mode);
        changed = true;
    }
    if ((selected & support_property_change::DIMS_TUNNEL) != 0) {
        beam->flags = with_flag(beam->flags, SupportFlag::dims_tunnel, previous.dims_tunnel);
        changed = true;
    }
}

void SupportPropertiesEntry::undo_rail_connector(SupportRailConnector* connector, bool& changed) const {
    auto const selected = changes;
    if ((selected & 0x10) != 0) {
        connector->color_index = previous.color;
        changed = true;
    }
    if ((selected & 0x8) != 0) {
        connector->set_properties(previous.color_mode);
        changed = true;
    }
    if ((selected & support_property_change::DIMS_TUNNEL) != 0) {
        connector->flags = with_flag(connector->flags, SupportFlag::dims_tunnel, previous.dims_tunnel);
        changed = true;
    }
    if ((selected & support_property_change::PREFAB_PATH) != 0) {
        connector->path().assign(previous.prefab_path);
        changed = true;
    }
    for (std::int32_t index = 0; index != 3; ++index) {
        auto const bits = support_parameter_change_flags(index).flags;
        if ((bits & selected) != 0) {
            connector->parameters[static_cast<std::size_t>(index)] = previous.parameters[static_cast<std::size_t>(index)];
            changed = true;
        }
    }
}

void SupportPropertiesEntry::undo_footer(SupportFooterNode* footer, bool& changed) const {
    auto const selected = changes;
    if ((selected & support_property_change::FOOTER_ROTATION) != 0) {
        footer->set_rotation(previous.footer_rotation);
        changed = true;
    }
    if ((selected & support_property_change::FOOTER_HEIGHT_OFFSET) != 0) {
        footer->set_height_offset(previous.footer_height_offset);
        changed = true;
    }
    if ((selected & support_property_change::footer_connection_style) != 0) {
        footer->set_connection_style(previous.footer_connection_style);
        changed = true;
    }
    if ((selected & support_property_change::footer_base_style) != 0) {
        footer->set_footer_type(previous.footer_base_style);
        changed = true;
    }
    if ((selected & 0x10) != 0) {
        footer->color_index = previous.color;
        changed = true;
    }
    if ((selected & 0x8) != 0) {
        footer->set_properties(previous.color_mode);
        changed = true;
    }
    if ((selected & support_property_change::DIMS_TUNNEL) != 0) {
        footer->flags = with_flag(footer->flags, SupportFlag::dims_tunnel, previous.dims_tunnel);
        changed = true;
    }
}

void SupportPropertiesEntry::undo_free_node(SupportFreeNode* free_node, bool& changed) const {
    auto const selected = changes;
    auto position = free_node->free_position;
    if ((selected & support_property_change::FREE_NODE_X) != 0) {
        position.x = previous.free_node_position.x;
        free_node->set_position(position);
        changed = true;
    }
    if ((selected & support_property_change::FREE_NODE_Y) != 0) {
        position.y = previous.free_node_position.y;
        free_node->set_position(position);
        changed = true;
    }
    if ((selected & support_property_change::FREE_NODE_Z) != 0) {
        position.z = previous.free_node_position.z;
        free_node->set_position(position);
        changed = true;
    }
}
}
