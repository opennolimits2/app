#pragma once

#include "nolimits/coaster_style.hpp"
#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

struct EditObjectMatrixStack;
struct Car;

}

namespace engine {

struct JobState;

}

namespace nolimits {

struct RollbobSketchLine {
    engine::Vector3<float> first;
    engine::Vector3<float> second;
};

void add_band_m_sitdown_zero_car_edit_objects(EditObjectMatrixStack* stack);

struct SpikeVerticalSpinEngine {
    double mass = 0;
    double max_rotation_speed = 0;
    double moment_of_inertia = 0;
    double center_of_mass_shift_x = 0;
    double rolling_resistance = 0;
};

}
