#include "nolimits/commands/generate_final_wooden_supports_command.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/colorable_support_component.hpp"
#include "nolimits/commands/clear_generated_supports_command.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint32_t SUPPORTS_CHANGED_CHANGES = 0x4000;

}

template <typename Owned, typename Size, typename Insert>
bool GenerateFinalWoodenSupportsCommand::restore_nodes(std::int32_t created, std::vector<Owned>& redo, Size current_size, Insert insert, bool changed) {
    ASSERT(static_cast<std::int32_t>(redo.size()) == created);
    if (created >= 1) {
        for (auto remaining = static_cast<std::uint64_t>(created) + 1; remaining > 1; --remaining) {
            auto const index = static_cast<std::uint32_t>(remaining - 2);
            insert(static_cast<std::int32_t>(current_size()), redo.data()[index]);
        }
        changed = true;
    }
    redo.clear();
    return changed;
}

bool GenerateFinalWoodenSupportsCommand::execute(engine::JobState* job_state) {
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    auto changed = false;
    if (clear_previous) {
        auto* const clear_command = new ClearGeneratedSupportsCommand(park, coaster_index);
        engine::IntrusivePointer<NLCommand> const release_on_exit{clear_command};
        changed = add_preceding(job_state, clear_command);
    }
    if (!first_execution) {
        changed = restore_nodes(free_nodes_created, redo_free_nodes, [&] { return supports->free_nodes.size(); }, [&](std::int32_t index, OwnedFreeNode& node) { supports->insert_owned_free_node(index, node); }, changed);
        changed = restore_nodes(footers_created, redo_footer_nodes, [&] { return supports->footer_nodes.size(); }, [&](std::int32_t index, OwnedFooterNode& node) { supports->insert_owned_footer_node(index, node); }, changed);
        changed = restore_nodes(beams_created, redo_beams, [&] { return supports->beams.size(); }, [&](std::int32_t index, OwnedSupportBeam& beam) { supports->insert_owned_beam(index, beam); }, changed);
        for (auto& entry : undo_rascs) {
            auto* const base_track = coaster->track_at(entry.track_index).base_track;
            ASSERT(static_cast<std::int32_t>(base_track->track_points.size()) == entry.point_index);
            engine::IntrusivePointer<SupportTrackPoint> const point{
                new SupportTrackPoint(entry.distance, std::make_unique<SupportRailConnector>(&entry.prefab, entry.properties, entry.color, entry.dims_tunnel))};
            base_track->add_track_point(point.get());
        }
        if (!changed) {
            return false;
        }
        std::uint32_t const flags = SUPPORTS_CHANGED_CHANGES;
        coaster->add_changes(flags);
        return true;
    }
    beams_created = 0;
    free_nodes_created = 0;
    footers_created = 0;
    ASSERT(undo_rascs.empty());
    for (std::size_t index = 0; index < supports->generated_footer_nodes.size();) {
        if (!has_flag(supports->generated_footer_nodes[index]->flags, SupportFlag::generated)) {
            ++index;
            continue;
        }
        auto const count = static_cast<std::int32_t>(supports->footer_nodes.size());
        auto node = supports->take_generated_footer_node(index);
        supports->insert_owned_footer_node(count, node);
        ++footers_created;
        changed = true;
    }
    for (std::size_t index = 0; index < supports->generated_free_nodes.size();) {
        if (!has_flag(supports->generated_free_nodes[index]->flags, SupportFlag::generated)) {
            ++index;
            continue;
        }
        auto const count = static_cast<std::int32_t>(supports->free_nodes.size());
        auto node = supports->take_generated_free_node(index);
        supports->insert_owned_free_node(count, node);
        ++free_nodes_created;
        changed = true;
    }
    for (std::size_t index = 0; index < supports->generated_beams.size();) {
        if (!has_flag(supports->generated_beams[index]->flags, SupportFlag::generated)) {
            ++index;
            continue;
        }
        auto const count = static_cast<std::int32_t>(supports->beams.size());
        auto beam = supports->take_generated_beam(index);
        supports->insert_owned_beam(count, beam);
        ++beams_created;
        changed = true;
    }
    for (std::size_t index = 0; index < supports->attachments.size();) {
        auto* const connector = supports->attachments[index].get();
        if (!has_flag(connector->flags, SupportFlag::generated)) {
            ++index;
            continue;
        }
        ASSERT(connector->owner_point == nullptr);
        auto const* const owner_track = connector->owner_track;
        ASSERT(owner_track != nullptr);
        BaseTrack* const base_track = const_cast<CustomTrack*>(owner_track);
        auto const distance = base_track->vertex_span_position_from_step_coord({.value = connector->track_position});
        auto& element = undo_rascs.emplace_back();
        element.distance = distance;
        element.track_index = coaster->index_of_base_track(base_track);
        element.point_index = static_cast<std::int32_t>(base_track->track_points.size());
        element.prefab.size = connector->size;
        element.prefab.path.assign(connector->path());
        element.prefab.kind = static_cast<std::uint32_t>(connector->kind);
        element.color = connector->color_index;
        SupportFlag const connector_flags = connector->flags;
        element.properties = static_cast<std::uint8_t>(support_prefab_properties(&connector_flags));
        element.dims_tunnel = has_flag(connector->flags, SupportFlag::dims_tunnel);
        engine::IntrusivePointer<SupportTrackPoint> const point{new SupportTrackPoint(distance, supports->take_attachment(index))};
        base_track->add_track_point(point.get());
        changed = true;
    }
    first_execution = false;
    if (!changed) {
        return false;
    }
    std::uint32_t const flags = SUPPORTS_CHANGED_CHANGES;
    coaster->add_changes(flags);
    return true;
}

void GenerateFinalWoodenSupportsCommand::undo(engine::JobState*) {
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    for (auto entry = undo_rascs.end(); entry != undo_rascs.begin();) {
        auto* const base_track = coaster->track_at((entry - 1)->track_index).base_track;
        base_track->remove_track_point((entry - 1)->point_index);
        --entry;
    }
    for (std::int32_t created = 0; created < beams_created; ++created) {
        auto beam = supports->remove_beam_at(static_cast<std::int32_t>(supports->beams.size()) - 1);
        redo_beams.push_back(std::move(beam));
    }
    for (std::int32_t created = 0; created < free_nodes_created; ++created) {
        auto node = supports->take_free_node(static_cast<std::int32_t>(supports->free_nodes.size()) - 1);
        redo_free_nodes.push_back(std::move(node));
    }
    for (std::int32_t created = 0; created < footers_created; ++created) {
        auto node = supports->take_footer_node(static_cast<std::int32_t>(supports->footer_nodes.size()) - 1);
        redo_footer_nodes.push_back(std::move(node));
    }
    std::uint32_t const flags = SUPPORTS_CHANGED_CHANGES;
    coaster->add_changes(flags);
}
}
