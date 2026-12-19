#include "nolimits/commands/change_support_properties_command.hpp"

#include "engine/allege.hpp"
#include "nolimits/change_support_properties_command.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/park.hpp"
#include "nolimits/pick_object_iterator.hpp"
#include "nolimits/query_selected_support_locators_iterator.hpp"
#include "nolimits/support_rail_connector.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint32_t SUPPORTS_CHANGED_CHANGES = 0x4000;
}

ChangeSupportPropertiesCommand::ChangeSupportPropertiesCommand(Park* owner, std::int32_t new_coaster_index, std::uint32_t const* new_changes,
                                                                   SupportProperties const* new_properties)
    : ParkCommand(owner) {
    properties.parameters = new_properties->parameters;
    properties.prefab_path.assign(new_properties->prefab_path);
    properties.color = new_properties->color;
    properties.beam_rotation = new_properties->beam_rotation;
    properties.beam_size = new_properties->beam_size;
    properties.footer_rotation = new_properties->footer_rotation;
    properties.footer_height_offset = new_properties->footer_height_offset;
    properties.start_extension = new_properties->start_extension;
    properties.end_extension = new_properties->end_extension;
    properties.beam_offset = new_properties->beam_offset;
    properties.start_height_offset = new_properties->start_height_offset;
    properties.end_height_offset = new_properties->end_height_offset;
    properties.free_node_position = new_properties->free_node_position;
    properties.absolute_roll = new_properties->absolute_roll;
    properties.color_mode = new_properties->color_mode;
    properties.beam_type = new_properties->beam_type;
    properties.beam_node_type = new_properties->beam_node_type;
    properties.beam_lod_priority = new_properties->beam_lod_priority;
    properties.footer_connection_style = new_properties->footer_connection_style;
    properties.footer_base_style = new_properties->footer_base_style;
    properties.dims_tunnel = new_properties->dims_tunnel;
    properties.no_start_cap = new_properties->no_start_cap;
    properties.no_end_cap = new_properties->no_end_cap;
    properties.no_caps_for_lods = new_properties->no_caps_for_lods;
    properties.display_screws = new_properties->display_screws;
    coaster_index = new_coaster_index;
    changes = *new_changes;
    auto const coaster_position = static_cast<std::size_t>(static_cast<std::int64_t>(new_coaster_index));
    ASSERT_VECTOR_INDEX(coaster_position, owner->coasters.size());
    QuerySelectedSupportLocatorsPickObjectIterator iterator(owner->coasters[coaster_position].get());
    owner->apply_visitor(PickVisitMode::every_pick, &iterator);
    auto const locator_count = iterator.locator_count();
    entries.resize(locator_count);
    for (std::size_t index = 0; index != locator_count; ++index) {
        entries[index].locator = *iterator.locator_at(index);
    }
    set_name("Change Support Properties");
}

ChangeSupportPropertiesCommand::~ChangeSupportPropertiesCommand() = default;

bool ChangeSupportPropertiesCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto const first = entries.begin();
    auto const last = entries.end();
    if (first == last) {
        return false;
    }
    auto* const supports = coaster->supports.get();
    auto changed = false;
    for (auto entry = first; entry != last; ++entry) {
        auto* const support = supports->resolve_support(entry->locator);
        if (support == nullptr) {
            continue;
        }
        if (auto* const beam = const_cast<SupportBeam*>(support->query_as_beam()); beam != nullptr) {
            execute_beam(*entry, beam, changed);
            continue;
        }
        if (auto* const connector = const_cast<SupportRailConnector*>(support->query_as_rail_connector()); connector != nullptr) {
            execute_rail_connector(*entry, connector, changed);
            continue;
        }
        auto const* const node = support->query_as_node();
        if (node == nullptr) {
            continue;
        }
        if (auto* const beam_node = const_cast<SupportBeamNode*>(node->query_as_beam_node()); beam_node != nullptr) {
            if ((changes & support_property_change::beam_node_type) == 0) {
                continue;
            }
            entry->previous.beam_node_type = beam_node->node_type;
            if (properties.beam_node_type == beam_node->node_type) {
                continue;
            }
            entry->changes |= support_property_change::beam_node_type;
            beam_node->set_node_type(properties.beam_node_type);
            changed = true;
            continue;
        }
        if (auto* const footer = const_cast<SupportFooterNode*>(node->query_as_footer_node()); footer != nullptr) {
            execute_footer(*entry, footer, changed);
            continue;
        }
        if (auto* const free_node = const_cast<SupportFreeNode*>(node->query_as_free_node()); free_node != nullptr) {
            execute_free_node(*entry, free_node, changed);
        }
    }
    if (changed) {
        std::uint32_t const supports_changed = SUPPORTS_CHANGED_CHANGES;
        coaster->add_changes(supports_changed);
    }
    return changed;
}

void ChangeSupportPropertiesCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto const first = entries.begin();
    auto const last = entries.end();
    if (first == last) {
        return;
    }
    auto* const supports = coaster->supports.get();
    auto changed = false;
    for (auto entry = first; entry != last; ++entry) {
        auto* const support = supports->resolve_support(entry->locator);
        if (support == nullptr) {
            continue;
        }
        if (auto* const beam = const_cast<SupportBeam*>(support->query_as_beam()); beam != nullptr) {
            entry->undo_beam(beam, changed);
            continue;
        }
        if (auto* const connector = const_cast<SupportRailConnector*>(support->query_as_rail_connector()); connector != nullptr) {
            entry->undo_rail_connector(connector, changed);
            continue;
        }
        auto const* const node = support->query_as_node();
        if (node == nullptr) {
            continue;
        }
        if (auto* const beam_node = const_cast<SupportBeamNode*>(node->query_as_beam_node()); beam_node != nullptr) {
            if ((entry->changes & support_property_change::beam_node_type) != 0) {
                beam_node->set_node_type(entry->previous.beam_node_type);
                changed = true;
            }
            continue;
        }
        if (auto* const footer = const_cast<SupportFooterNode*>(node->query_as_footer_node()); footer != nullptr) {
            entry->undo_footer(footer, changed);
            continue;
        }
        if (auto* const free_node = const_cast<SupportFreeNode*>(node->query_as_free_node()); free_node != nullptr) {
            entry->undo_free_node(free_node, changed);
        }
    }
    if (changed) {
        std::uint32_t const supports_changed = SUPPORTS_CHANGED_CHANGES;
        coaster->add_changes(supports_changed);
    }
}

engine::IntrusivePointer<NLCommand> ChangeSupportPropertiesCommand::create(Park* park, std::int32_t coaster_index, std::uint32_t const* changes,
                                                                           SupportProperties const* properties) {
    return engine::IntrusivePointer<NLCommand>{new ChangeSupportPropertiesCommand(park, coaster_index, changes, properties)};
}
}
