#include "nolimits/rail_connector_model.hpp"

#include "engine/linear_algebra.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/final_render_create_rasc_input.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/template_collision.hpp"
#include "nolimits/track_segment_build.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {

namespace {

using Vector3 = engine::Vector3<float>;

constexpr float TEXTURE_SCALE = 0.7692308f;
constexpr std::int32_t painted_model_options = 1;
constexpr std::int32_t unpainted_model_options = 0x21;
constexpr std::uint32_t BOLT_RENDER_LAYERS = 0x10000;

}

void build_rail_connector_model(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* table,
                                engine::FilePath* model_path, engine::Matrix4x3rm<float> const* matrix, float sky_light_factor, bool near_detail,
                                bool unpainted_metal) {
    if (model_path->text.empty()) {
        return;
    }
    std::int32_t const options = unpainted_metal ? unpainted_model_options : painted_model_options;
    auto const texture_scale = TEXTURE_SCALE;
    Vector3 const texture_size = {.x = texture_scale, .y = texture_scale, .z = texture_scale};
    auto const model = scene_object_cache_instance->load_cached_model(context, model_path, &options, &texture_size);
    if (model.get() == nullptr) {
        return;
    }
    builder->push_matrix();
    builder->multiply(*matrix);
    model.get()->append_model_to_builder(builder,
                                         {.scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f},
                                          .offset_position = {.x = matrix->rows[0][3], .y = matrix->rows[1][3], .z = matrix->rows[2][3]},
                                          .randomizes_offset = true},
                                         nullptr);
    if (near_detail && model->collision != nullptr) {
        auto const frame = builder->current_matrix();
        BoltPlacementOptions const bolt_options;
        Vector3 const unit_scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
        target->place_bolt_instances(&model->collision->nodes, context, table, &BOLT_RENDER_LAYERS, &frame, &bolt_options, &unit_scale,
                                     sky_light_factor, 1.0f);
    }
    builder->pop_matrix();
}

void FinalRenderCreateRascInput::build_rail_connector_scaled_model(engine::JobState* context, engine::Matrix4x3rm<float> const* matrix, engine::FilePath* model_path,
                                                                     float scale) {
    if (model_path->text.empty()) {
        return;
    }
    std::int32_t const options = type;
    auto const texture_scale = TEXTURE_SCALE;
    Vector3 const texture_size = {.x = texture_scale, .y = texture_scale, .z = texture_scale};
    auto const model = scene_object_cache_instance->load_cached_model(context, model_path, &options, &texture_size);
    if (model.get() == nullptr) {
        return;
    }
    auto scaled = *matrix;
    auto const previous_normalizes = builder->normalizes_vectors;
    builder->normalizes_vectors = true;
    for (auto& row : scaled.rows) {
        row[1] = row[1] * scale;
        row[2] = row[2] * scale;
    }
    builder->push_matrix();
    builder->multiply(scaled);
    model.get()->append_model_to_builder(builder,
                                         {.scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f},
                                          .offset_position = {.x = matrix->rows[0][3], .y = matrix->rows[1][3], .z = matrix->rows[2][3]},
                                          .randomizes_offset = true},
                                         nullptr);
    builder->pop_matrix();
    builder->normalizes_vectors = previous_normalizes;
}

}
