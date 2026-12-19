#include "nolimits/commands/change_support_rail_connector_command.hpp"

#include "engine/allege.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/park.hpp"
#include "nolimits/pick_object_iterator.hpp"
#include "nolimits/query_selected_support_locators_iterator.hpp"
#include "nolimits/support_rail_connector.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint32_t SUPPORTS_CHANGED_CHANGES = 0x4000;

bool is_attached_to_connector(SupportRailConnector const* connector, SupportNode const* node) {
    auto const* const rail_node = node->query_as_rail_node();
    if (rail_node == nullptr) {
        return false;
    }
    auto const index = connector->support_node_index(rail_node, false);
    return static_cast<std::uint32_t>(index - 1) <= 0xfffffffd;
}
}

ChangeSupportRailConnectorTypeOrSizeCommand::ChangeSupportRailConnectorTypeOrSizeCommand(Park* owner, std::int32_t new_coaster_index,
                                                                                             bool new_changes_type, std::int32_t new_kind,
                                                                                             bool new_changes_size, double new_size)
    : ParkCommand(owner),
      size(new_size),
      coaster_index(new_coaster_index),
      kind(new_kind),
      changes_type(new_changes_type),
      changes_size(new_changes_size) {
    auto coaster = owner->retain_coaster(new_coaster_index);
    QuerySelectedSupportLocatorsPickObjectIterator iterator(coaster.get());
    owner->apply_visitor(PickVisitMode::every_pick, &iterator);
    for (auto const& locator : iterator.locators) {
        if (locator.type != SupportHandleType::rail_connector) {
            continue;
        }
        entries.emplace_back(RailConnectorEntry{.locator = locator});
    }
    set_name(!changes_type ? "Change Rail Connector Size" : "Change Rail Connector Type");
}

ChangeSupportRailConnectorTypeOrSizeCommand::~ChangeSupportRailConnectorTypeOrSizeCommand() = default;

bool ChangeSupportRailConnectorTypeOrSizeCommand::execute(engine::JobState* job_state) {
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
        auto* const connector = const_cast<SupportRailConnector*>(support->query_as_rail_connector());
        if (connector == nullptr) {
            continue;
        }
        auto const previous_kind = connector->kind;
        entry->previous_kind = previous_kind;
        entry->previous_size = connector->size;
        if (changes_type && kind != previous_kind) {
            std::vector<Support*> attached_beams;
            auto const beam_count = static_cast<std::uint32_t>(supports->beams.size());
            for (std::uint64_t beam_index = 0; static_cast<std::int32_t>(beam_count) >= 1 && beam_index != beam_count; ++beam_index) {
                auto* const beam = supports->checked_beam(static_cast<std::int32_t>(beam_index));
                if (is_attached_to_connector(connector, beam->start_node) || is_attached_to_connector(connector, beam->end_node)) {
                    attached_beams.push_back(beam);
                }
            }
            if (!attached_beams.empty()) {
                delete_supports(job_state, coaster_index, supports, attached_beams);
            }
            connector->set_kind(static_cast<std::uint32_t>(kind));
            ASSERT(connector->used_support_node_count > 0);
            std::uint32_t const changes = SUPPORTS_CHANGED_CHANGES;
            coaster->add_changes(changes);
            changed = true;
        }
        if (!changes_size) {
            continue;
        }
        if (entry->previous_size == size) {
            continue;
        }
        connector->set_size(size);
        std::uint32_t const changes = SUPPORTS_CHANGED_CHANGES;
        coaster->add_changes(changes);
        changed = true;
    }
    return changed;
}

void ChangeSupportRailConnectorTypeOrSizeCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto const first = entries.begin();
    auto const last = entries.end();
    if (first == last) {
        return;
    }
    auto* const supports = coaster->supports.get();
    for (auto entry = first; entry != last; ++entry) {
        auto* const support = supports->resolve_support(entry->locator);
        if (support == nullptr) {
            continue;
        }
        auto* const connector = const_cast<SupportRailConnector*>(support->query_as_rail_connector());
        if (connector == nullptr) {
            continue;
        }
        if (changes_type && entry->previous_kind != connector->kind) {
            connector->set_kind(static_cast<std::uint32_t>(entry->previous_kind));
            std::uint32_t const changes = SUPPORTS_CHANGED_CHANGES;
            coaster->add_changes(changes);
        }
        if (changes_size &&!(entry->previous_size == connector->size)) {
            connector->set_size(entry->previous_size);
            std::uint32_t const changes = SUPPORTS_CHANGED_CHANGES;
            coaster->add_changes(changes);
        }
    }
}
}
