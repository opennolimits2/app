#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct Park;

struct PreviousAndCurrent {
    float previous;
    float current;
};

struct ParkEnvironmentCommand : ParkCommand {
    engine::FilePath environment_path;
    engine::FilePath previous_environment_path;
    bool first_execution;
    bool override_date;
    bool previous_override_date;
    std::array<std::uint8_t, 4> date;
    std::array<std::uint8_t, 4> previous_date;
    bool previous_override_weather;
    bool override_weather;
    PreviousAndCurrent rain;
    PreviousAndCurrent snow;
    PreviousAndCurrent wind;
    PreviousAndCurrent fog;
    PreviousAndCurrent cloud;
    PreviousAndCurrent overcast;
    PreviousAndCurrent thunder;

    explicit ParkEnvironmentCommand(Park* owner);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;

private:
    static float dialog_wind_from_speed(float speed);
};

}
