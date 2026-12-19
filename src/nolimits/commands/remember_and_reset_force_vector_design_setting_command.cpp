#include "nolimits/commands/remember_and_reset_force_vector_design_setting_command.hpp"

#include "nolimits/force_vector_designer_dialog.hpp"

#include <vector>

namespace nolimits {
void RememberAndResetForceVectorDesignSettingCommand::reset_to_pair(std::vector<engine::Spline::KeyValue>& points, double end_value) {
    if (points.size() > 2) {
        points.resize(2);
    }
    if (points.size() == 2) {
        points[1].value = end_value;
    }
}

RememberAndResetForceVectorDesignSettingCommand::RememberAndResetForceVectorDesignSettingCommand(ForceVectorDesignerDialog* owner)
    : dialog(engine::IntrusivePointer<ForceVectorDesignerDialog>::retained(owner)) {
    set_name("Remember FVD Setting");
}

RememberAndResetForceVectorDesignSettingCommand::~RememberAndResetForceVectorDesignSettingCommand() = default;

bool RememberAndResetForceVectorDesignSettingCommand::execute(engine::JobState*) {
    auto& design = dialog->design;
    start_speed = design.start_speed;
    total_time = design.total_time;
    absolute_roll = design.settings.absolute_roll;
    constant_speed = design.settings.constant_speed;
    if (&vertical_points != &design.vertical_points) {
        vertical_points = design.vertical_points;
    }
    reset_to_pair(design.vertical_points, 1.0);
    if (&lateral_points != &design.lateral_points) {
        lateral_points = design.lateral_points;
    }
    reset_to_pair(design.lateral_points, 0.0);
    if (&roll_points != &design.roll_points) {
        roll_points = design.roll_points;
    }
    reset_to_pair(design.roll_points, 0.0);
    dialog->settings_remembered();
    return true;
}

void RememberAndResetForceVectorDesignSettingCommand::undo(engine::JobState*) {
    auto& design = dialog->design;
    design.start_speed = start_speed;
    design.total_time = total_time;
    design.settings.absolute_roll = absolute_roll;
    design.settings.constant_speed = constant_speed;
    if (&design.vertical_points != &vertical_points) {
        design.vertical_points = vertical_points;
    }
    if (&design.lateral_points != &lateral_points) {
        design.lateral_points = lateral_points;
    }
    if (&design.roll_points != &roll_points) {
        design.roll_points = roll_points;
    }
    dialog->settings_restored();
}
}
