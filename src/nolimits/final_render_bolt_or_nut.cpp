#include "nolimits/final_render_bolt_or_nut.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/program_environment.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/final_render_explicit_elements.hpp"
#include "nolimits/final_render_instanced_model.hpp"
#include "nolimits/final_render_level_of_detail.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/track.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace nolimits {
namespace {
constexpr std::int32_t LOOKUP_DEVIATION_COUNT = 23;

constexpr std::array<double, LOOKUP_DEVIATION_COUNT> DEVIATION_THRESHOLDS = {
    0.004, 0.0055, 0.007, 0.008, 0.01, 0.013,
    0.017, 0.019, 0.022, 0.024, 0.027, 0.03,
    0.032, 0.036, 0.041, 0.046, 0.05, 0.055,
    0.065, 0.075, 0.085, 0.09, 0.095,
};

constexpr std::array<double, LOOKUP_DEVIATION_COUNT> DEVIATION_RESULTS = {
    0.0016, 0.0024, 0.0032, 0.004, 0.005, 0.0065,
    0.008, 0.0095, 0.011, 0.013, 0.015, 0.016,
    0.017, 0.018, 0.02, 0.022, 0.025, 0.028,
    0.032, 0.038, 0.044, 0.048, 0.05,
};
}

FinalRenderBoltOrNut::FinalRenderBoltOrNut(std::int32_t bolt_type, std::uint32_t const* render_layers, float factor)
    : type(static_cast<std::uint8_t>(bolt_type)) {
    set_sky_light_factor(factor, true);
    auto const octree_flags = flags | engine::GameObjectFlag::secondary_octree;
    set_flags(octree_flags);
    set_render_layers(*render_layers);
}

void FinalRenderBoltOrNut::acquire_instanced_data(float visible_distance, engine::JobState* context, PathTable* style, void* extra) {
    auto& shared_entry = final_render_bolt_or_nut_instanced_data[type];
    instanced_data = shared_entry.lock();
    if (instanced_data == nullptr) {
        instanced_data = std::make_shared<FinalRenderBoltOrNutInstancedData>();
        shared_entry = instanced_data;
        auto* const data = instanced_data.get();
        ASSERT(data->element_count < 1);
        auto const element_index = data->element_count;
        data->element_count = element_index + 1;
        data->elements[element_index].build_level_of_detail_element(context, style, extra, type, 0);
        FinalRenderExplicitElements explicit_elements;
        if (data->element_count >= 1) {
            std::int64_t index = 0;
            auto* element = data->elements.data();
            do {
                explicit_elements.append(element);
                ++index;
                ++element;
            } while (index < data->element_count);
        }
        data->model.build(context, &explicit_elements);
    }
    auto* const data = instanced_data.get();
    ASSERT(data->element_count > 0);
    auto& level = levels[0];
    ASSERT(level.elements == nullptr);
    level.elements = data->elements.data();
    level.squared_visible_distance = visible_distance * visible_distance;
    apply_instanced_model(&data->model);
}

engine::Matrix4x3rm<float> random_bolt_matrix(engine::Matrix4x3rm<float> const* scale_source, engine::Vector3<float> const* position, float spread) {
    auto scale = 1.0f;
    auto inverse_scale = 1.0;
    if (scale_source != nullptr) {
        auto const& row = scale_source->rows[0];
        float const length_squared = row[0] * row[0] + row[1] * row[1] + row[2] * row[2];
        if (length_squared > 0 && length_squared != 1.0f) {
            scale = std::sqrt(length_squared);
            inverse_scale = static_cast<double>(1.0f / scale);
        }
    }
    auto const random = engine::random_fraction();
    auto const angle = static_cast<float>(random * engine::radians(360.0f));
    double jitter = 0;
    double unused_jitter = 0;
    lookup_deviation_pair(&jitter, &unused_jitter, static_cast<double>(scale * spread));
    auto matrix = engine::Matrix4x3rm<float>::identity();
    matrix.translate_locally(position->x, position->y, position->z);
    matrix.rotate_locally_around_z(angle);
    matrix.rotate_locally_around_x(engine::radians(90.0f));
    auto const factor = static_cast<float>(inverse_scale * (jitter + jitter));
    matrix.rows[0][0] = matrix.rows[0][0] * factor;
    matrix.rows[0][1] = matrix.rows[0][1] * factor;
    matrix.rows[1][0] = matrix.rows[1][0] * factor;
    matrix.rows[1][1] = matrix.rows[1][1] * factor;
    matrix.rows[2][0] = matrix.rows[2][0] * factor;
    matrix.rows[2][1] = matrix.rows[2][1] * factor;
    matrix.rows[0][2] = matrix.rows[0][2] * factor;
    matrix.rows[1][2] = matrix.rows[1][2] * factor;
    matrix.rows[2][2] = matrix.rows[2][2] * factor;
    return matrix;
}

void lookup_deviation_pair(double* first, double* second, double value) {
    auto const scale = 0x1.bb67ae8584ca8p0;
    auto const target = value * scale;
    auto previous = std::fabs(DEVIATION_THRESHOLDS[0] - target);
    std::size_t index = 0;
    while (index + 1 < DEVIATION_THRESHOLDS.size()) {
        auto const current = std::fabs(DEVIATION_THRESHOLDS[index + 1] - target);
        if (!(current < previous)) {
            break;
        }
        previous = current;
        ++index;
    }
    *first = DEVIATION_THRESHOLDS[index] / scale;
    *second = DEVIATION_RESULTS[index];
}

void add_bolt_or_nut_mesh(std::shared_ptr<CreationMeshTemplate> const& model, CreationMeshBuilder* builder, engine::Vector3<float> const* offset,
                          float scale) {
    auto* const mesh_model = model.get();
    if (mesh_model == nullptr) {
        return;
    }
    auto const x = offset->x;
    auto const y = offset->y;
    auto const z = offset->z;
    if (x == 0 && y == 0 && scale == 1.0f && z == 0) {
        mesh_model->append_model(builder);
        return;
    }
    auto const zero = scale * 0.0f;
    engine::Matrix4x3rm<float> const matrix = {.rows = {{{scale, zero, zero, x}, {zero, scale, zero, y}, {zero, zero, scale, z}}}};
    builder->push_matrix();
    builder->multiply(matrix);
    mesh_model->append_model(builder);
    builder->pop_matrix();
}

FinalRenderBoltOrNut::~FinalRenderBoltOrNut() = default;

std::int32_t FinalRenderBoltOrNut::select_level_of_detail(engine::ViewState const& view) const {
    auto const distance = view.level_of_detail_distance(bounding_box.center);
    return distance <= levels[0].squared_visible_distance ? 0 : -1;
}
}
