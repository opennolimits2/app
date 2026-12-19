#include "nolimits/commands/clear_generated_supports_command.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/delete_track_point_sub_command.hpp"
#include "nolimits/park.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {

template <typename Node>
void ClearGeneratedSupportsCommand::collect_generated(std::vector<std::unique_ptr<Node>> const& nodes, std::vector<Support*>& collected) {
    for (std::int64_t index = 0; index < static_cast<std::int32_t>(nodes.size()); ++index) {
        auto const position = static_cast<std::uint32_t>(index);
        ASSERT_VECTOR_INDEX(position, nodes.size());
        Support* const support = nodes[position].get();
        if (!has_flag(support->flags, SupportFlag::generated)) {
            continue;
        }
        collected.push_back(support);
    }
}

bool ClearGeneratedSupportsCommand::execute(engine::JobState* job_state) {
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    std::vector<Support*> generated;
    collect_generated(supports->free_nodes, generated);
    collect_generated(supports->footer_nodes, generated);
    collect_generated(supports->beams, generated);
    auto const track_count = static_cast<std::int32_t>(coaster->tracks.size());
    if (track_count >= 1) {
        for (std::uint32_t track_index = 0; track_index != static_cast<std::uint32_t>(track_count); ++track_index) {
            auto* const base_track = coaster->checked_track(track_index).base_track;
            if (base_track == nullptr) {
                continue;
            }
            auto const point_count = static_cast<std::int32_t>(base_track->track_points.size());
            for (std::int32_t point_index = 0; point_index < point_count; ++point_index) {
                auto* const rail_connector = base_track->track_point(point_index)->support_rail_connector();
                if (rail_connector == nullptr) {
                    continue;
                }
                if (!has_flag(rail_connector->flags, SupportFlag::generated)) {
                    continue;
                }
                generated.push_back(rail_connector);
            }
        }
    }
    auto changed = delete_supports(job_state, coaster_index, supports, generated);
    auto const reverse_track_count = static_cast<std::int32_t>(coaster->tracks.size());
    if (reverse_track_count >= 1) {
        for (auto track_index = static_cast<std::uint32_t>(reverse_track_count); track_index != 0;) {
            --track_index;
            auto* const base_track = coaster->checked_track(track_index).base_track;
            if (base_track == nullptr) {
                continue;
            }
            auto const point_count = static_cast<std::int32_t>(base_track->track_points.size());
            for (auto point_index = point_count - 1; point_index >= 0; --point_index) {
                auto* const track_point = base_track->track_point(point_index);
                auto* const rail_connector = track_point->support_rail_connector();
                if (rail_connector == nullptr) {
                    continue;
                }
                if (!has_flag(rail_connector->flags, SupportFlag::generated)) {
                    continue;
                }
                engine::IntrusivePointer<DeleteTrackPointSubCommand> const created(new DeleteTrackPointSubCommand(park, track_point));
                auto const added = add_following(job_state, created.get());
                changed = added || changed;
            }
        }
    }
    return changed;
}
}
