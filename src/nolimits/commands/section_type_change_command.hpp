#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/section.hpp"
#include "nolimits/section_type_change_record.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct NLCoaster;
struct Park;

struct SectionTypeChangeCommand : ParkCommand {
    std::int32_t coaster_index = 0;
    SectionType section_type = SectionType::track;
    std::vector<SectionTypeChangeRecord> records;

    SectionTypeChangeCommand(Park* owner, std::int32_t index, SectionType type);
    ~SectionTypeChangeCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
};

}
