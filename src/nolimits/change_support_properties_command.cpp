#include "nolimits/commands/change_support_properties_command.hpp"

#include "nolimits/change_support_properties_command.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/editor_support_panels.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/support_beams_build.hpp"
#include "nolimits/support_rail_connector.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {

template <typename Value, typename Stored, typename Apply>
void SupportPropertiesEntry::exchange_property(std::uint32_t change_bit, Stored& stored, Value current, Value wanted, bool& changed, Apply apply) {
    stored = static_cast<Stored>(current);
    if (wanted == current) {
        return;
    }
    changes |= change_bit;
    apply();
    changed = true;
}

void ChangeSupportPropertiesCommand::execute_beam(SupportPropertiesEntry& entry, SupportBeam* beam, bool& changed) const {
    auto const selected = changes;
    auto const& wanted = properties;
    auto& previous = entry.previous;
    if ((selected & support_property_change::beam_type) != 0) {
        entry.exchange_property<BeamType>(support_property_change::beam_type, previous.beam_type, beam->type, wanted.beam_type, changed,
                                         [&] { beam->type = wanted.beam_type; });
    }
    if ((selected & support_property_change::BEAM_SIZE_X) != 0) {
        entry.exchange_property<float>(support_property_change::BEAM_SIZE_X, previous.beam_size.x, beam->size.x, wanted.beam_size.x, changed,
                                 [&] { beam->size.x = wanted.beam_size.x; });
    }
    if ((selected & support_property_change::BEAM_SIZE_Y) != 0) {
        entry.exchange_property<float>(support_property_change::BEAM_SIZE_Y, previous.beam_size.y, beam->size.y, wanted.beam_size.y, changed,
                                 [&] { beam->size.y = wanted.beam_size.y; });
    }
    if ((selected & support_property_change::ABSOLUTE_ROLL) != 0) {
        auto temporary_flags = beam->flags;
        auto const absolute = static_cast<std::uint32_t>(roll_mode_is_absolute(&temporary_flags));
        entry.exchange_property<std::uint32_t>(support_property_change::ABSOLUTE_ROLL, previous.absolute_roll, absolute, wanted.absolute_roll, changed,
                                         [&] { beam->set_roll_mode_absolute(wanted.absolute_roll); });
    }
    if ((selected & support_property_change::BEAM_ROTATION) != 0) {
        entry.exchange_property<float>(support_property_change::BEAM_ROTATION, previous.beam_rotation, beam->roll, wanted.beam_rotation, changed,
                                 [&] { beam->set_roll(wanted.beam_rotation); });
    }
    if ((selected & support_property_change::NO_START_CAP) != 0) {
        entry.exchange_property<std::uint32_t>(support_property_change::NO_START_CAP, previous.no_start_cap, has_flag(beam->flags, SupportFlag::open_start_cap),
                                         wanted.no_start_cap, changed, [&] {
                                             beam->flags = with_flag(beam->flags, SupportFlag::open_start_cap, wanted.no_start_cap);
                                         });
    }
    if ((selected & support_property_change::NO_END_CAP) != 0) {
        entry.exchange_property<std::uint32_t>(support_property_change::NO_END_CAP, previous.no_end_cap, has_flag(beam->flags, SupportFlag::open_end_cap),
                                         wanted.no_end_cap, changed, [&] {
                                             beam->flags = with_flag(beam->flags, SupportFlag::open_end_cap, wanted.no_end_cap);
                                         });
    }
    if ((selected & support_property_change::NO_CAPS_FOR_LODS) != 0) {
        entry.exchange_property<std::uint32_t>(support_property_change::NO_CAPS_FOR_LODS, previous.no_caps_for_lods,
                                         has_flag(beam->flags, SupportFlag::open_caps_for_lods), wanted.no_caps_for_lods, changed, [&] {
                                             beam->flags = with_flag(beam->flags, SupportFlag::open_caps_for_lods, wanted.no_caps_for_lods);
                                         });
    }
    if ((selected & support_property_change::DISPLAY_SCREWS) != 0) {
        entry.exchange_property<std::uint32_t>(support_property_change::DISPLAY_SCREWS, previous.display_screws,
                                         has_flag(beam->flags, SupportFlag::display_bolts), wanted.display_screws, changed, [&] {
                                             beam->flags = with_flag(beam->flags, SupportFlag::display_bolts, wanted.display_screws);
                                             if (!wanted.display_screws) {
                                                 beam->deselect_beam_nodes();
                                             }
                                         });
    }
    if ((selected & support_property_change::beam_lod_priority) != 0) {
        entry.exchange_property<std::uint32_t>(support_property_change::beam_lod_priority, previous.beam_lod_priority, beam->group(),
                                         wanted.beam_lod_priority, changed, [&] { beam->set_group(wanted.beam_lod_priority); });
    }
    if ((selected & support_property_change::START_EXTENSION) != 0) {
        entry.exchange_property<float>(support_property_change::START_EXTENSION, previous.start_extension, beam->start_extension, wanted.start_extension,
                                 changed, [&] { beam->start_extension = wanted.start_extension; });
    }
    if ((selected & support_property_change::END_EXTENSION) != 0) {
        entry.exchange_property<float>(support_property_change::END_EXTENSION, previous.end_extension, beam->end_extension, wanted.end_extension, changed,
                                 [&] { beam->end_extension = wanted.end_extension; });
    }
    if ((selected & support_property_change::BEAM_OFFSET) != 0) {
        entry.exchange_property<float>(support_property_change::BEAM_OFFSET, previous.beam_offset, beam->offset.x, wanted.beam_offset, changed, [&] {
            beam->set_offsets(wanted.beam_offset, 0.0f, beam->start_height_offset, beam->end_height_offset);
        });
    }
    if ((selected & support_property_change::START_HEIGHT_OFFSET) != 0) {
        entry.exchange_property<float>(support_property_change::START_HEIGHT_OFFSET, previous.start_height_offset, beam->start_height_offset,
                                 wanted.start_height_offset, changed,
                                 [&] { beam->set_offsets(beam->offset.x, 0.0f, wanted.start_height_offset, beam->end_height_offset); });
    }
    if ((selected & support_property_change::END_HEIGHT_OFFSET) != 0) {
        entry.exchange_property<float>(support_property_change::END_HEIGHT_OFFSET, previous.end_height_offset, beam->end_height_offset,
                                 wanted.end_height_offset, changed,
                                 [&] { beam->set_offsets(beam->offset.x, beam->offset.y, beam->start_height_offset, wanted.end_height_offset); });
    }
    if ((selected & 0x10) != 0) {
        entry.exchange_property<std::int32_t>(0x10, previous.color, beam->color_index, wanted.color, changed,
                                        [&] { beam->color_index = wanted.color; });
    }
    if ((selected & 0x8) != 0) {
        auto temporary_flags = beam->flags;
        entry.exchange_property<std::uint32_t>(0x8, previous.color_mode, support_prefab_properties(&temporary_flags),
                                         wanted.color_mode, changed, [&] { beam->set_properties(wanted.color_mode); });
    }
    if ((selected & support_property_change::DIMS_TUNNEL) != 0) {
        entry.exchange_property<std::uint32_t>(support_property_change::DIMS_TUNNEL, previous.dims_tunnel, has_flag(beam->flags, SupportFlag::dims_tunnel),
                                         wanted.dims_tunnel, changed, [&] {
                                             beam->flags = with_flag(beam->flags, SupportFlag::dims_tunnel, wanted.dims_tunnel);
                                         });
    }
}

void ChangeSupportPropertiesCommand::execute_rail_connector(SupportPropertiesEntry& entry, SupportRailConnector* connector, bool& changed) const {
    auto const selected = changes;
    auto const& wanted = properties;
    auto& previous = entry.previous;
    if ((selected & 0x10) != 0) {
        entry.exchange_property<std::int32_t>(0x10, previous.color, connector->color_index, wanted.color, changed,
                                        [&] { connector->color_index = wanted.color; });
    }
    if ((selected & 0x8) != 0) {
        auto temporary_flags = connector->flags;
        entry.exchange_property<std::uint32_t>(0x8, previous.color_mode, support_prefab_properties(&temporary_flags),
                                         wanted.color_mode, changed, [&] { connector->set_properties(wanted.color_mode); });
    }
    if ((selected & support_property_change::DIMS_TUNNEL) != 0) {
        entry.exchange_property<std::uint32_t>(support_property_change::DIMS_TUNNEL, previous.dims_tunnel,
                                         has_flag(connector->flags, SupportFlag::dims_tunnel), wanted.dims_tunnel, changed, [&] {
                                             connector->flags = with_flag(connector->flags, SupportFlag::dims_tunnel, wanted.dims_tunnel);
                                         });
    }
    if ((selected & support_property_change::PREFAB_PATH) != 0) {
        entry.previous.prefab_path.assign(connector->path());
        if (!(entry.previous.prefab_path.text == wanted.prefab_path.text)) {
            entry.changes |= support_property_change::PREFAB_PATH;
            connector->path().assign(wanted.prefab_path);
            changed = true;
        }
    }
    for (std::int32_t index = 0; index != 3; ++index) {
        auto const bits = support_parameter_change_flags(index).flags;
        if ((bits & selected) == 0) {
            continue;
        }
        auto const position = static_cast<std::size_t>(index);
        entry.exchange_property<double>(bits, previous.parameters[position], connector->parameters[position], wanted.parameters[position], changed,
                                  [&] { connector->parameters[position] = wanted.parameters[position]; });
    }
}

void ChangeSupportPropertiesCommand::execute_footer(SupportPropertiesEntry& entry, SupportFooterNode* footer, bool& changed) const {
    auto const selected = changes;
    auto const& wanted = properties;
    auto& previous = entry.previous;
    if ((selected & support_property_change::FOOTER_ROTATION) != 0) {
        entry.exchange_property<float>(support_property_change::FOOTER_ROTATION, previous.footer_rotation, footer->rotation, wanted.footer_rotation, changed,
                                 [&] { footer->set_rotation(wanted.footer_rotation); });
    }
    if ((selected & support_property_change::FOOTER_HEIGHT_OFFSET) != 0) {
        entry.exchange_property<float>(support_property_change::FOOTER_HEIGHT_OFFSET, previous.footer_height_offset, footer->height_offset,
                                 wanted.footer_height_offset, changed, [&] { footer->set_height_offset(wanted.footer_height_offset); });
    }
    if ((selected & support_property_change::footer_connection_style) != 0) {
        entry.exchange_property<FooterConnectionStyle>(support_property_change::footer_connection_style, previous.footer_connection_style,
                                                 footer->connection_style, wanted.footer_connection_style, changed,
                                                 [&] { footer->set_connection_style(wanted.footer_connection_style); });
    }
    if ((selected & support_property_change::footer_base_style) != 0) {
        entry.exchange_property<FooterType>(support_property_change::footer_base_style, previous.footer_base_style, footer->footer_type,
                                      wanted.footer_base_style, changed, [&] { footer->set_footer_type(wanted.footer_base_style); });
    }
    if ((selected & 0x10) != 0) {
        entry.exchange_property<std::int32_t>(0x10, previous.color, footer->color_index, wanted.color, changed,
                                        [&] { footer->color_index = wanted.color; });
    }
    if ((selected & 0x8) != 0) {
        auto temporary_flags = footer->flags;
        entry.exchange_property<std::uint32_t>(0x8, previous.color_mode, support_prefab_properties(&temporary_flags),
                                         wanted.color_mode, changed, [&] { footer->set_properties(wanted.color_mode); });
    }
    if ((selected & support_property_change::DIMS_TUNNEL) != 0) {
        entry.exchange_property<std::uint32_t>(support_property_change::DIMS_TUNNEL, previous.dims_tunnel,
                                         has_flag(footer->flags, SupportFlag::dims_tunnel), wanted.dims_tunnel, changed, [&] {
                                             footer->flags = with_flag(footer->flags, SupportFlag::dims_tunnel, wanted.dims_tunnel);
                                         });
    }
}

void ChangeSupportPropertiesCommand::execute_free_node(SupportPropertiesEntry& entry, SupportFreeNode* free_node, bool& changed) const {
    auto const selected = changes;
    auto const& wanted = properties;
    auto& previous = entry.previous;
    auto position = free_node->free_position;
    if ((selected & support_property_change::FREE_NODE_X) != 0) {
        entry.exchange_property<float>(support_property_change::FREE_NODE_X, previous.free_node_position.x, position.x, wanted.free_node_position.x, changed,
                                 [&] {
                                     position.x = wanted.free_node_position.x;
                                     free_node->set_position(position);
                                 });
    }
    if ((selected & support_property_change::FREE_NODE_Y) != 0) {
        entry.exchange_property<float>(support_property_change::FREE_NODE_Y, previous.free_node_position.y, position.y, wanted.free_node_position.y, changed,
                                 [&] {
                                     position.y = wanted.free_node_position.y;
                                     free_node->set_position(position);
                                 });
    }
    if ((selected & support_property_change::FREE_NODE_Z) != 0) {
        entry.exchange_property<float>(support_property_change::FREE_NODE_Z, previous.free_node_position.z, position.z, wanted.free_node_position.z, changed,
                                 [&] {
                                     position.z = wanted.free_node_position.z;
                                     free_node->set_position(position);
                                 });
    }
}

}
