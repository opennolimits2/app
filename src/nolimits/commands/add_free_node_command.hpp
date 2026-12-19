#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/commands/park_command_with_index.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/support_handle.hpp"

#include <cstdint>

namespace nolimits {
struct AddFreeNodeCommand : ParkCommandWithIndex {
    static engine::IntrusivePointer<NLCommand> create(Park* park, std::int32_t coaster_index, engine::Vector3<float> const* position,
                                                    SupportFlag const* slot_bits, bool select);

    std::int32_t coaster_index = 0;
    std::int32_t inserted_index = -1;
    engine::Vector3<float> position;
    SupportFlag slot_bits{};
    bool select = false;

    AddFreeNodeCommand(Park* owner, std::int32_t new_coaster_index, engine::Vector3<float> const* new_position, SupportFlag const* new_slot_bits,
                         bool new_select);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    std::int32_t inserted_element_index() const override;
};
}
