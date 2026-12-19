#pragma once

#include "engine/render_list_node.hpp"
#include "nolimits/model_color_detail.hpp"

#include <cstdint>

namespace nolimits {
struct FinalRenderModelFlags {
    bool train_model;
    bool sky_light_varies;
    bool new_specular;
    bool insert_missing_materials;
    bool ties_without_color_map;
    bool ties_as_flat_color;
    bool accent_materials;
    bool second_accent_materials;
    bool floor_materials;
    bool chassis_materials;
    bool nylon_materials;
    bool second_wheel_materials;
    bool diffuse_color_blend_materials;

    void apply_level_of_detail_flags(ModelColorDetail detail);
};
}
