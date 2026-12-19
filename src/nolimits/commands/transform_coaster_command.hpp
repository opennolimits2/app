#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/commands/park_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

struct NLCoaster;
struct Park;

enum class CoasterTransformType {
    none,
    mirror_across_xy,
    mirror_across_yz,
};

struct TransformCoasterCommand : ParkCommand {
    static engine::IntrusivePointer<NLCommand> create(Park* park, std::int32_t coaster_index, engine::Vector3<double> const* translation,
                                                    engine::Vector3<double> const* pivot_and_rotation, CoasterTransformType type);

    engine::Vector3<double> translation;
    engine::Vector3<double> pivot_and_rotation;
    std::vector<engine::IntrusivePointer<engine::RefObject>> mementos;
    std::int32_t coaster_index = 0;
    CoasterTransformType type = CoasterTransformType::none;

    TransformCoasterCommand(Park* owner, std::int32_t index, engine::Vector3<double> const* new_translation,
                              engine::Vector3<double> const* new_pivot_and_rotation, CoasterTransformType new_type);
    ~TransformCoasterCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;

private:
    std::uint32_t mirror_transfer_connections(engine::JobState* job_state, NLCoaster* coaster);
};

}
