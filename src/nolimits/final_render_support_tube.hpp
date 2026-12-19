#pragma once

#include "nolimits/creation_mesh.hpp"
#include "engine/matrix.hpp"
#include "nolimits/supports.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct SupportNodeMainBeam {
    SupportBeam* beam = nullptr;
    engine::Vector3<float> direction;
    float size = 0;
    bool rectangular = false;

    bool select_from(SupportNode const* node);
};

float hollow_profile_wall_thickness(float width, float height);
float i_profile_flange_thickness(float width, float height);
float h_profile_flange_thickness(float width, float height);

bool beam_attachment_frame(SupportBeam const* beam, engine::Matrix4x3rm<float>& frame, float relative_position);

bool beams_joinable(SupportNode const* node, SupportBeam const* first, SupportBeam const* second);

void beam_joint(Supports const* supports, SupportBeam const* beam, SupportNode const* node, bool* cap, float* bend_angle,
                engine::Vector3<float>* bend_axis, bool* rounded_joint);

}
