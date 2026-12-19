#include "nolimits/commands/support_beam_nodes_to_free_nodes_command.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/log_function.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/park.hpp"
#include "nolimits/pick_object_iterator.hpp"
#include "nolimits/query_selected_support_locators_iterator.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
struct BeamNodeHandleOrder {
    bool operator()(SupportHandle const& left, SupportHandle const& right) const {
        ASSERT(left.type == SupportHandleType::beam_node && right.type == SupportHandleType::beam_node);
        return left.index > right.index || (left.index == right.index && left.sub_index > right.sub_index);
    }
};
}

SupportBeamNodesToFreeNodesCommand::SupportBeamNodesToFreeNodesCommand(Park* owner, std::int32_t new_coaster_index)
    : ParkCommand(owner), coaster_index(new_coaster_index) {
    auto const coaster = owner->retain_coaster(coaster_index);
    if (coaster->supports != nullptr) {
        QuerySelectedSupportLocatorsPickObjectIterator iterator(coaster.get());
        owner->apply_visitor(PickVisitMode::every_pick, &iterator);
        std::vector<SupportHandle> selected;
        for (auto const& locator : iterator.locators) {
            if (locator.type == SupportHandleType::beam_node) {
                selected.push_back(locator);
            }
        }
        set_name(selected.size() > 1 ? "Beam Nodes to Free Nodes" : "Beam Node to Free Node");
        std::sort(selected.begin(), selected.end(), BeamNodeHandleOrder{});
        for (auto const& handle : selected) {
            {
                auto const text = handle.text();
                engine::log_leveled(engine::LogLevel::notice, "%s\n", text.c_str());
            }
            handles.emplace_back(handle);
        }
    }
}

SupportBeamNodesToFreeNodesCommand::~SupportBeamNodesToFreeNodesCommand() = default;

void SupportBeamNodesToFreeNodesCommand::undo(engine::JobState*) {
}

bool SupportBeamNodesToFreeNodesCommand::execute(engine::JobState* job_state) {
    if (handles.empty()) {
        return false;
    }
    auto executed = false;
    std::uint64_t count = 0;
    std::uint64_t first = 0;
    std::int32_t beam_index = -1;
    std::uint64_t position = 0;
    while (position < handles.size()) {
        auto const& handle = handles[position];
        ASSERT(handle.type == SupportHandleType::beam_node);
        if (count == 0) {
            beam_index = handle.index;
            first = position;
            count = 1;
            ++position;
            continue;
        }
        if (handle.index == beam_index) {
            ++count;
            ++position;
            continue;
        }
        execute_batch(job_state, beam_index, first, count);
        count = 0;
        executed = true;
    }
    if (count != 0) {
        execute_batch(job_state, beam_index, first, count);
        executed = true;
    }
    return executed;
}
}
