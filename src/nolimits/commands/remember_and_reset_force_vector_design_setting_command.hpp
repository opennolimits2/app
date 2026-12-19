#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/spline.hpp"
#include "nolimits/command.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct ForceVectorDesignerDialog;

struct RememberAndResetForceVectorDesignSettingCommand : NLCommand {
    engine::IntrusivePointer<ForceVectorDesignerDialog> dialog;
    std::vector<engine::Spline::KeyValue> vertical_points;
    std::vector<engine::Spline::KeyValue> lateral_points;
    std::vector<engine::Spline::KeyValue> roll_points;
    double start_speed;
    double total_time;
    bool absolute_roll;
    bool constant_speed;

    explicit RememberAndResetForceVectorDesignSettingCommand(ForceVectorDesignerDialog* owner);
    ~RememberAndResetForceVectorDesignSettingCommand() override;
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;

private:
    static void reset_to_pair(std::vector<engine::Spline::KeyValue>& points, double end_value);
};

}
