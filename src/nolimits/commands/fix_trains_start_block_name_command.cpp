#include "nolimits/commands/fix_trains_start_block_name_command.hpp"

#include "engine/intrusive_pointer.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/train_setup.hpp"
#include "nolimits/train_slot.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
FixTrainsStartBlockNameCommand::FixTrainsStartBlockNameCommand(Park* owner, std::int32_t new_coaster_index, char const* new_previous_name,
                                                                   char const* new_name)
    : ParkCommand(owner), previous_name(new_previous_name), name(new_name), coaster_index(new_coaster_index) {
    set_name("Fix trains start block names");
}

bool FixTrainsStartBlockNameCommand::execute(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto setup = coaster->train_setup();
    if (first_execution) {
        if (!previous_name.empty()) {
            auto const train_count = static_cast<std::uint64_t>(setup.train_count);
            for (std::uint64_t index = 0; index != train_count; ++index) {
                auto const& slot_name = setup.trains.data()[index].name;
                if (slot_name.empty()) {
                    continue;
                }
                if (slot_name != previous_name) {
                    continue;
                }
                block_indices.push_back(static_cast<std::int32_t>(index));
            }
        }
        first_execution = false;
    }
    for (auto const index : block_indices) {
        setup.trains.data()[index].name.assign(name);
    }
    if (!block_indices.empty()) {
        coaster->set_train_setup(setup, true);
    }
    return !block_indices.empty();
}

void FixTrainsStartBlockNameCommand::undo(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto setup = coaster->train_setup();
    for (auto const index : block_indices) {
        setup.trains.data()[index].name.assign(previous_name);
    }
    coaster->set_train_setup(setup, true);
}
}
