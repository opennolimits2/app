#include "nolimits/commands/delete_beam_command.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/delete_beam_node_command.hpp"
#include "nolimits/commands/delete_footer_node_command.hpp"
#include "nolimits/commands/delete_free_node_command.hpp"
#include "nolimits/park.hpp"
#include "nolimits/pick_object.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
namespace {

void store_memento(engine::IntrusivePointer<engine::RefObject>& memento, PickObject* pick_object, std::int32_t index) {
    memento = pick_object->create_pick_memento(static_cast<std::uint64_t>(static_cast<std::int64_t>(index)), ~std::uint64_t{0});
}
}

bool DeleteFreeNodeCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    store_memento(memento, supports->free_nodes_pick_object.get(), node_index);
    supports->remove_free_node_at(node_index);
    coaster->add_supports_changes();
    return true;
}

bool DeleteBeamCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    store_memento(memento, supports->beams_pick_object.get(), beam_index);
    auto* const beam = supports->checked_beam(beam_index);
    start_handle = supports->to_handle(beam->start_node);
    end_handle = supports->to_handle(beam->end_node);
    supports->delete_beam_at(beam_index);
    coaster->add_supports_changes();
    return true;
}

bool DeleteFooterNodeCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    store_memento(memento, supports->footer_nodes_pick_object.get(), node_index);
    supports->remove_footer_node_at(node_index);
    coaster->add_supports_changes();
    return true;
}

bool DeleteBeamNodeCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    auto* const beam = supports->checked_beam(beam_index);
    store_memento(memento, as_pick_object(beam->pick_object.get()), node_index);
    beam->delete_beam_node_at(node_index);
    coaster->add_supports_changes();
    return true;
}

template <typename Command, typename... Arguments>
bool ParkCommand::run_delete_command(engine::JobState* job_state, Arguments... arguments) {
    engine::IntrusivePointer<Command> const created(new Command(park, arguments...));
    return add_preceding(job_state, created.get());
}

bool ParkCommand::delete_supports(engine::JobState* job_state, std::int32_t coaster_index, Supports* supports, std::vector<Support*>& deleted_supports) {
    auto remaining = deleted_supports;
    supports->add_dependent_supports(remaining);
    bool changed = false;
    for (auto position = remaining.size(); position != 0;) {
        --position;
        auto* const support = remaining[position];
        auto* const beam = const_cast<SupportBeam*>(support->query_as_beam());
        if (beam != nullptr) {
            auto const handle = supports->to_handle(beam);
            ASSERT(handle.type == SupportHandleType::beam);
            beam->selected = false;
            ASSERT(static_cast<std::uint32_t>(beam->beam_nodes.size()) == 0);
            changed |= run_delete_command<DeleteBeamCommand>(job_state, coaster_index, handle.index);
            continue;
        }
        auto* const node = const_cast<SupportNode*>(support->query_as_node());
        if (node == nullptr) {
            if (support->query_as_rail_connector() != nullptr) {
                continue;
            }
            engine::Tools::intern_error("trying to delete unknown support");
        }
        auto* const free_node = const_cast<SupportFreeNode*>(node->query_as_free_node());
        if (free_node != nullptr) {
            auto const handle = supports->to_handle(free_node);
            ASSERT(handle.type == SupportHandleType::free_node);
            free_node->selected = false;
            changed |= run_delete_command<DeleteFreeNodeCommand>(job_state, coaster_index, handle.index);
            continue;
        }
        auto* const footer_node = const_cast<SupportFooterNode*>(node->query_as_footer_node());
        if (footer_node != nullptr) {
            auto const handle = supports->to_handle(footer_node);
            ASSERT(handle.type == SupportHandleType::footer_node);
            footer_node->selected = false;
            changed |= run_delete_command<DeleteFooterNodeCommand>(job_state, coaster_index, handle.index);
            continue;
        }
        auto* const beam_node = const_cast<SupportBeamNode*>(node->query_as_beam_node());
        if (beam_node == nullptr) {
            if (node->query_as_rail_node() != nullptr) {
                engine::Tools::intern_error("trying to delete rail-connector-node");
            }
            engine::Tools::intern_error("trying to delete unknown support");
        }
        auto const handle = supports->to_handle(beam_node);
        ASSERT(handle.type == SupportHandleType::beam_node);
        beam_node->selected = false;
        changed |= run_delete_command<DeleteBeamNodeCommand>(job_state, coaster_index, handle.index, handle.sub_index);
    }
    return changed;
}
}
