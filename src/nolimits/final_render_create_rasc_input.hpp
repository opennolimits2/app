#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct FilePath;
struct JobState;
}

namespace nolimits {
struct CreationMeshBuilder;
struct CreationMeshTemplate;
struct PathTable;
struct RailConnectorPlacement;
struct SupportNodeMainBeam;

struct FinalRenderCreateRascInput {
    GameObjectRegistrationTarget* target = nullptr;
    CreationMeshBuilder* builder = nullptr;
    PathTable* table = nullptr;
    RailConnectorPlacement* placement = nullptr;
    engine::Matrix4x3rm<float> track_frame;
    engine::Matrix4x3rm<float> connector_frame;
    Track const* track_host = nullptr;
    SupportNodeMainBeam* main_beam = nullptr;
    engine::IntrusivePointer<engine::RefObject> support_material;
    engine::IntrusivePointer<engine::RefObject> tie_material;
    void* coaster_style_settings = nullptr;
    std::int32_t type = 0;
    float sky_light_factor = 0;
    bool near_detail = false;
    bool unpainted_metal = false;

    void build_rail_connector_clamp(engine::JobState* context, engine::Matrix4x3rm<float> const* matrix, engine::FilePath* model_path, float scale,
                                    bool band_m_style, bool tube_spine);
    void build_rail_connector_scaled_model(engine::JobState* context, engine::Matrix4x3rm<float> const* matrix, engine::FilePath* model_path, float scale);
    void build_rail_connector_sized_tube(engine::JobState* context, engine::Matrix4x3rm<float> const* matrix, float tube_width, float tube_length, float tube_height);
    void build_rail_connector_tube_pair(engine::JobState* context, engine::Matrix4x3rm<float> const* matrix, engine::FilePath* model_path, float tube_width,
                                        float tube_height);
    void add_connector_tube(engine::RefObject* material, std::int32_t segments, std::uint32_t options, engine::Vector3<float> const& from,
                            engine::Vector3<float> const& to, float radius);
    void add_cached_main_tube(engine::Vector3<float> const& from, engine::Vector3<float> const& to, float radius);
    void build_model_from_input(engine::JobState* context, char const* path_text, engine::Matrix4x3rm<float> const* frame);
    void recompute_int_900_flanged_tubes(engine::JobState* context, char const* text, float second_point_y, float minimum_radius, float offset,
                                         std::int32_t flange_count);
    void place_tie_instance(engine::JobState* context, CreationMeshTemplate const* model, engine::Matrix4x3rm<float> const& matrix);
};
}
