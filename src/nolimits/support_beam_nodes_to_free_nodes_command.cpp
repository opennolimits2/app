#include "nolimits/commands/support_beam_nodes_to_free_nodes_command.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/log_function.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/add_beam_command.hpp"
#include "nolimits/commands/add_free_node_command.hpp"
#include "nolimits/commands/change_beam_start_or_end_node_command.hpp"
#include "nolimits/commands/delete_beam_command.hpp"
#include "nolimits/commands/delete_beam_node_command.hpp"
#include "nolimits/commands/modify_beam_node_rel_pos_command.hpp"
#include "nolimits/commands/move_support_beam_node_between_beams_command.hpp"
#include "nolimits/park.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
struct NodeSeriesEntry {
    SupportNode* node = nullptr;
    float position = 0;
};

struct NewBeam {
    SupportBeam* beam = nullptr;
    float start = 0;
    float end = 0;
};

struct BeamNodeSplitOrder {
    bool operator()(BeamNodeSplit const& left, BeamNodeSplit const& right) const {
        return left.position < right.position;
    }
};

}

template <typename Command, typename... Arguments>
void SupportBeamNodesToFreeNodesCommand::add_following_command(engine::JobState* job_state, Arguments... arguments) {
    engine::IntrusivePointer<Command> const created(new Command(park, coaster_index, arguments...));
    add_following(job_state, created.get());
}

void SupportBeamNodesToFreeNodesCommand::execute_batch(engine::JobState* job_state, std::int32_t beam_index, std::uint64_t first, std::uint64_t count) {
    engine::log_verbose("Batch: %zu (%zu)\n", static_cast<std::size_t>(first), static_cast<std::size_t>(count));
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    ASSERT(supports != nullptr);
    auto* const beam = supports->checked_beam(beam_index);
    std::vector<BeamNodeSplit> splits;
    for (std::uint64_t offset = 0; offset != count; ++offset) {
        auto const* const handle = handles.data() + (first + offset);
        ASSERT(handle->type == SupportHandleType::beam_node);
        engine::log_verbose("  process %d %d\n", handle->index, handle->sub_index);
        auto* const beam_node = supports->resolve_beam_node(*handle);
        SupportBeamFrames frames;
        auto const node_position = beam_node->position(&frames);
        SupportFlag const free_node_flags{};
        auto added_free_node = AddFreeNodeCommand::create(park, coaster_index, &node_position, &free_node_flags, false);
        add_following(job_state, added_free_node.get());
        auto const free_node_index = static_cast<AddFreeNodeCommand*>(added_free_node.get())->inserted_element_index();
        auto const beam_total = static_cast<std::int32_t>(supports->beams.size());
        for (std::int64_t index = 0; index < beam_total; ++index) {
            auto* const attached = supports->checked_beam(static_cast<std::int32_t>(index));
            if (attached->start_node == beam_node) {
                add_following_command<ChangeBeamStartOrEndNodeCommand>(job_state, static_cast<std::int32_t>(index), false, free_node_index);
            }
            if (attached->end_node == beam_node) {
                add_following_command<ChangeBeamStartOrEndNodeCommand>(job_state, static_cast<std::int32_t>(index), true, free_node_index);
            }
        }
        splits.push_back(BeamNodeSplit{.handle = {.type = SupportHandleType::free_node, .index = free_node_index, .sub_index = 0, .rail_index = 0},
                                       .beam_node = nullptr,
                                       .position = beam_node->relative_position});
        ASSERT(handle->type == SupportHandleType::beam_node);
        engine::IntrusivePointer<NLCommand> const deleted_beam_node{new DeleteBeamNodeCommand(park, coaster_index, handle->index, handle->sub_index)};
        add_following(job_state, deleted_beam_node.get());
    }
    auto const remaining = static_cast<std::uint32_t>(beam->beam_nodes.size());
    engine::log_verbose("Remaining: %d\n", static_cast<std::int32_t>(remaining));
    for (std::int64_t index = 0; index < static_cast<std::int32_t>(remaining); ++index) {
        ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(index), beam->beam_nodes.size());
        auto* const node = beam->beam_nodes[index].get();
        splits.push_back(BeamNodeSplit{.handle = {}, .beam_node = node, .position = node->relative_position});
    }
    std::sort(splits.begin(), splits.end(), BeamNodeSplitOrder{});
    for (auto const& split : splits) {
        engine::log_verbose("Split at %f\n", static_cast<double>(split.position));
    }
    std::vector<NodeSeriesEntry> series;
    series.push_back(NodeSeriesEntry{.node = beam->start_node, .position = 0.0f});
    for (auto const& split : splits) {
        if (split.handle.type == SupportHandleType::none) {
            continue;
        }
        auto* const free_node = supports->resolve_free_node(split.handle);
        series.push_back(NodeSeriesEntry{.node = free_node, .position = split.position});
    }
    series.push_back(NodeSeriesEntry{.node = beam->end_node, .position = 1.0f});
    SupportBeamParameters parameters{.type = beam->type,
                                     .size = beam->size,
                                     .flags = beam->flags,
                                     .color = beam->color_index,
                                     .rotation = beam->roll,
                                     .beam_offset = beam->offset.x};
    ASSERT(series.size() >= 3);
    auto const inserted_index = beam_index + 1;
    std::vector<NewBeam> new_beams;
    for (std::size_t index = 1; index < series.size(); ++index) {
        auto const& previous = series[index - 1];
        auto const& current = series[index];
        auto const first_segment = index == 1;
        auto const last_segment = index + 1 == series.size();
        parameters.start_extension = first_segment ? beam->start_extension : 0.0f;
        parameters.start_height_offset = first_segment ? beam->start_height_offset : 0.0f;
        parameters.end_extension = last_segment ? beam->end_extension : 0.0f;
        parameters.end_height_offset = last_segment ? beam->end_height_offset : 0.0f;
        parameters.start = supports->to_handle(previous.node);
        parameters.end = supports->to_handle(current.node);
        {
            engine::IntrusivePointer<NLCommand> const inserted_beam_command{new AddBeamCommand(park, coaster_index, inserted_index, &parameters, true, false)};
            add_following(job_state, inserted_beam_command.get());
        }
        auto* const inserted_beam = supports->checked_beam(inserted_index);
        new_beams.push_back(NewBeam{.beam = inserted_beam, .start = previous.position, .end = current.position});
    }
    for (auto const& new_beam : new_beams) {
        engine::log_verbose("New Beam: %f .. %f\n", static_cast<double>(new_beam.start), static_cast<double>(new_beam.end));
    }
    if (static_cast<std::uint32_t>(beam->beam_nodes.size()) != 0) {
        auto const new_beam_total = static_cast<std::uint32_t>(new_beams.size());
        auto remaining_nodes = static_cast<std::int64_t>(static_cast<std::int32_t>(static_cast<std::uint32_t>(beam->beam_nodes.size())));
        while (true) {
            auto const node_index = remaining_nodes - 1;
            ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(node_index), beam->beam_nodes.size());
            auto* const node = beam->beam_nodes[node_index].get();
            auto const node_position = node->relative_position;
            if (new_beam_total != 0) {
                for (auto new_beam_index = static_cast<std::int64_t>(static_cast<std::int32_t>(new_beam_total)) - 1;; --new_beam_index) {
                    auto const& new_beam = new_beams.data()[new_beam_index];
                    auto const last = static_cast<std::uint32_t>(new_beam_index) == 0;
                    if (last || (node_position >= new_beam.start && node_position <= new_beam.end)) {
                        auto const span = new_beam.end - new_beam.start;
                        auto const ratio = (node_position - new_beam.start) / span;
                        auto const clamped = ratio > 0.0f ? std::fmin(ratio, 1.0f) : 0.0f;
                        auto const relative_position = !(span >= 0x1p-22f) ? 0.0f : clamped;
                        auto const moved_node = supports->to_handle(node);
                        auto const target_beam_index = supports->beam_index(new_beam.beam);
                        ASSERT(target_beam_index != -1);
                        add_following_command<MoveSupportBeamNodeBetweenBeamsCommand>(job_state, moved_node, target_beam_index);
                        auto const modified_node = supports->to_handle(node);
                        add_following_command<ModifyBeamNodeRelPosCommand>(job_state, modified_node, relative_position);
                    }
                    if (last) {
                        break;
                    }
                }
            }
            remaining_nodes = node_index;
            if (static_cast<std::uint32_t>(node_index) == 0) {
                break;
            }
        }
    }
    if (static_cast<std::uint32_t>(beam->beam_nodes.size()) == 0) {
        engine::IntrusivePointer<NLCommand> const deleted_beam{new DeleteBeamCommand(park, coaster_index, beam_index)};
        add_following(job_state, deleted_beam.get());
    }
}
}
