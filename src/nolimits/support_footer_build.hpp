#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_footer_instanced_data.hpp"
#include "nolimits/support_footer.hpp"
#include "nolimits/support_footer_description.hpp"

#include <cstdint>
#include <memory>

namespace engine {
struct JobState;
}

namespace nolimits {

struct PathTable;
struct SupportNodeMainBeam;

void weld_nearby_vertices(engine::MeshBase* mesh, float tolerance);

std::shared_ptr<FinalRenderFooterInstancedData> find_or_create_footer_instanced_data(std::int32_t description_count,
                                                                                       SupportFooterDescription const* descriptions, bool* created);

void build_support_footer_model(engine::JobState* context, GameObjectRegistrationTarget* target, PathTable* table,
                                SupportFooterDescription const* description, engine::Vector3<float> const* position, CreationMeshBuilder* builder,
                                float rotation, float value);

void build_support_footer_mount(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* table,
                                bool has_detailed_beam, bool cached, float mount_offset);

void build_support_footer_top(engine::JobState* context, CreationMeshBuilder* builder, SupportFooterDescription const* description, bool* round_top,
                              float horizontal_scale, float vertical_scale);

void build_support_footer_bolt_ring(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* table,
                                    FooterConnectionStyle connection_style, bool, SupportFooterDescription const* description, float half_width,
                                    float bolt_height, float rotation, float sky_light_factor);

void place_support_footer_bolt(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* table,
                               engine::Vector3<float> const* position, bool force_model, float scale);

void place_support_footer_nut(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* table,
                              engine::Vector3<float> const* position, bool force_model, float scale);

void append_support_footer_fin_nut(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget*, PathTable*,
                                   engine::Vector3<float> const* position, bool, bool, float scale);

}
