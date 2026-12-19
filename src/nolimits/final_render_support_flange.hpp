#pragma once

#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_moveable_lod_object2.hpp"
#include "nolimits/final_render_static_game_object.hpp"
#include "nolimits/final_render_static_lod_object2.hpp"
#include "nolimits/support_footer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

struct JobState;

}

namespace nolimits {

struct PathTable;

struct SupportBoltCircle {
    float radius;
    std::int32_t count;
};

SupportBoltCircle support_bolt_circle(float radius);

void build_support_plate_fasteners(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target,
                                   PathTable* style, std::int32_t places_fasteners, engine::RefObject* material, std::int32_t is_nut,
                                   std::int32_t upper_layer, float width, float height, float sky_light_factor);

void build_support_plate_bolts(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* style,
                               std::int32_t places_fasteners, engine::RefObject* material, std::int32_t upper_layer, float width, float height,
                               float sky_light_factor);

void build_support_plate_nuts(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* style,
                              std::int32_t places_fasteners, engine::RefObject* material, std::int32_t upper_layer, float width, float height,
                              float sky_light_factor);

void build_support_flange_bolt_ring(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target,
                                    PathTable* style, std::int32_t segments, std::int32_t places_bolts, engine::RefObject* material,
                                    std::int32_t upper_layer, float x, float y, float height, float radius, float sky_light_factor);

void build_support_flange_nut_ring(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target,
                                   PathTable* style, std::int32_t segments, std::int32_t places_bolts, engine::RefObject* material,
                                   std::int32_t upper_layer, float x, float y, float height, float radius, float sky_light_factor);

}
