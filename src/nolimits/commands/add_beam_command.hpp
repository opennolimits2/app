#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/vector.hpp"
#include "nolimits/beam_profile.hpp"
#include "nolimits/commands/park_command_with_index.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/support_handle.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct Park;

struct SupportBeamParameters {
    SupportHandle start;
    SupportHandle end;
    BeamType type = BeamType::none;
    engine::Vector2<float> size;
    SupportFlag flags{};
    std::int32_t color = 0;
    float rotation = 0;
    float start_extension = 0;
    float end_extension = 0;
    float beam_offset = 0;
    float start_height_offset = 0;
    float end_height_offset = 0;
};

struct AddBeamCommand : ParkCommandWithIndex {
    static engine::IntrusivePointer<NLCommand> create(Park* park, std::int32_t coaster_index, SupportBeamParameters const* parameters,
                                                    bool allow_parallel_beam, bool select);

    std::int32_t coaster_index = 0;
    std::int32_t inserted_index = -1;
    SupportBeamParameters parameters;
    bool allow_parallel_beam = false;
    bool select = false;

    AddBeamCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_inserted_index, SupportBeamParameters const* new_parameters,
                     bool new_allow_parallel_beam, bool new_select);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    std::int32_t inserted_element_index() const override;
};
}
