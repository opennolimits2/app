#pragma once

#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "engine/matrix.hpp"
#include "engine/model.hpp"
#include "engine/moving_object.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_instanced_model.hpp"
#include "nolimits/final_render_moveable_object.hpp"
#include "nolimits/final_render_object_create_element_interface.hpp"
#include "nolimits/game_object_registration_target.hpp"
#include "nolimits/model_color_detail.hpp"
#include "nolimits/track_mesh_context.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

namespace engine {
struct JobState;
}

namespace nolimits {

struct BoltFlangeParameters;
struct CreationMeshBuilder;
struct PathTable;
struct Track;

using FinalRenderElement = NLFinalRenderElement;

struct FinalRenderUniversalLevelOfDetail {
    NLFinalRenderElement* elements = nullptr;
    float squared_visible_distance = std::numeric_limits<float>::max();
};

struct FinalRenderMoveableUniversalLODObject1 : FinalRenderMoveableObject {
    ~FinalRenderMoveableUniversalLODObject1() override;
    std::int32_t select_level_of_detail(engine::ViewState const& view) const override;
    void render(engine::ViewState const* view, std::int32_t level_of_detail) override;

    std::array<FinalRenderUniversalLevelOfDetail, 1> levels;
};

struct FinalRenderBoltOrNutInstancedData;

struct FinalRenderBoltOrNut : FinalRenderMoveableUniversalLODObject1 {
    FinalRenderBoltOrNut(std::int32_t bolt_type, std::uint32_t const* render_layers, float factor);
    ~FinalRenderBoltOrNut() override;
    std::int32_t select_level_of_detail(engine::ViewState const& view) const override;

    std::uint8_t type;
    std::shared_ptr<FinalRenderBoltOrNutInstancedData> instanced_data;

    void acquire_instanced_data(float visible_distance, engine::JobState* context, PathTable* style, void* extra);
};

template <std::int32_t element_capacity>
struct FinalRenderMoveableInstancedLODElementData {
    std::int32_t element_count = 0;
    std::array<FinalRenderElement, element_capacity> elements;
    FinalRenderInstancedModel model;

    virtual ~FinalRenderMoveableInstancedLODElementData() = default;
};

struct FinalRenderBoltOrNutInstancedData : FinalRenderMoveableInstancedLODElementData<1> {};

inline std::array<std::weak_ptr<FinalRenderBoltOrNutInstancedData>, 13> final_render_bolt_or_nut_instanced_data{};

void append_to_render_entities(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::GameObject* object);
void lookup_deviation_pair(double* first, double* second, double value);

std::shared_ptr<CreationMeshTemplate> load_bolt_or_nut_model(engine::JobState* context, std::int32_t is_nut, bool is_second_variant);
std::shared_ptr<CreationMeshTemplate> load_first_bolt_model(engine::JobState* context);
std::shared_ptr<CreationMeshTemplate> load_first_nut_model(engine::JobState* context);
std::shared_ptr<CreationMeshTemplate> load_fourth_nut_model(engine::JobState* context);
void add_bolt_or_nut_mesh(std::shared_ptr<CreationMeshTemplate> const& model, CreationMeshBuilder* builder, engine::Vector3<float> const* offset,
                          float scale);
void build_bolt_geometry_default(engine::JobState* context, CreationMeshBuilder* builder);
void build_bolt_geometry_type_eight(engine::JobState* context, CreationMeshBuilder* builder);
void build_bolt_geometry_type_nine(engine::JobState* context, CreationMeshBuilder* builder);
void build_bolt_geometry_types_ten_and_eleven(engine::JobState* context, CreationMeshBuilder* builder, bool is_type_ten);
void build_bolt_geometry_type_twelve(engine::JobState* context, CreationMeshBuilder* builder);
void build_bolt_geometry_types_five_and_six(engine::JobState* context, CreationMeshBuilder* builder, bool is_type_six);

engine::Matrix4x3rm<float> random_bolt_matrix(engine::Matrix4x3rm<float> const* scale_source, engine::Vector3<float> const* position, float spread);
void add_random_bolt_mesh(CreationMeshBuilder* builder, engine::Vector3<float> const* position, std::int32_t is_nut, bool is_second_variant,
                          float spread);
void build_bolt_flange(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* style,
                       std::int32_t segments, std::int32_t count, engine::RefObject* material, std::int32_t is_nut,
                       BoltFlangeParameters const* parameters, float x, float y, float height, float radius, float inner_radius,
                       float sky_light_factor);
void place_bolt_flange(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* style,
                       std::int32_t segments, std::int32_t count, engine::RefObject* material, BoltFlangeParameters const* parameters, float x,
                       float y, float height, float radius, float inner_radius, float sky_light_factor);
void place_nut_flange(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* style,
                      std::int32_t segments, std::int32_t count, engine::RefObject* material, BoltFlangeParameters const* parameters, float x,
                      float y, float height, float radius, float inner_radius, float sky_light_factor);

}
