#pragma once

#include "engine/entity.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/wear_type.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_moveable_lod_object2.hpp"
#include "nolimits/final_render_static_game_object.hpp"
#include "nolimits/material_texture_path.hpp"
#include "nolimits/segment_mesh.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

struct Material;
struct Octree;

}

namespace nolimits {

struct CoasterStyleSettings;
struct PathTable;

engine::IntrusivePointer<engine::Entity> create_steel_catwalk_static(engine::JobState* job_state, SteelCatwalkSurface surface, PathTable* table,
                                                             CoasterStyleSettings* settings, std::vector<SegmentQuad>* quads, std::uint32_t first_color,
                                                             std::uint32_t second_color, bool reflective, bool builds_occluder);

engine::IntrusivePointer<engine::Entity> create_steel_catwalk_moveable(engine::JobState* job_state, SteelCatwalkSurface surface, PathTable* table,
                                                               CoasterStyleSettings* settings, std::vector<SegmentQuad>* quads, std::uint32_t first_color,
                                                               std::uint32_t second_color, bool reflective, bool builds_occluder);

}
