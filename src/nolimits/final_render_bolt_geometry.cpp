#include "nolimits/final_render_bolt_or_nut.hpp"

#include "engine/file_path.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/main_application.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {

namespace {

using MatrixRow = std::array<float, 4>;

constexpr std::int32_t standard_model_options = 1;
constexpr std::int32_t washer_six_options = 0x11;
constexpr float TEN_AND_ELEVEN_OFFSET = 0.02f;

constexpr MatrixRow DEFAULT_FIRST_ROW_ZERO = {0.034f, 0.0f, 0.0f, 0.03f};
constexpr MatrixRow DEFAULT_FIRST_ROW_ONE = {0.0f, 0.034f, 0.0f, 0.0f};
constexpr MatrixRow DEFAULT_FIRST_ROW_TWO = {0.0f, 0.0f, 0.034f, -0.007f};
constexpr MatrixRow DEFAULT_SECOND_ROW_ZERO = {0.034f, 0.0f, 0.0f, -0.03f};
constexpr MatrixRow DEFAULT_SECOND_ROW_TWO = {0.0f, 0.0f, 0.034f, 0.007f};

constexpr MatrixRow EIGHT_FIRST_ROW_ZERO = {0.028f, 0.0f, 0.0f, 0.03f};
constexpr MatrixRow EIGHT_FIRST_ROW_ONE = {0.0f, 0.028f, 0.0f, 0.0f};
constexpr MatrixRow EIGHT_FIRST_ROW_TWO = {0.0f, 0.0f, 0.028f, -0.007f};
constexpr MatrixRow EIGHT_SECOND_ROW_ZERO = {0.028f, 0.0f, 0.0f, -0.03f};
constexpr MatrixRow EIGHT_SECOND_ROW_TWO = {0.0f, 0.0f, 0.028f, 0.007f};

constexpr MatrixRow NINE_FIRST_ROW_ZERO = {0.035f, 0.0f, 0.0f, 0.07f};
constexpr MatrixRow NINE_FIRST_ROW_ONE = {0.0f, 0.035f, 0.0f, 0.0f};
constexpr MatrixRow NINE_FIRST_ROW_TWO = {0.0f, 0.0f, 0.035f, 0.0f};
constexpr MatrixRow NINE_SECOND_ROW_ZERO = {0.035f, 0.0f, 0.0f, -0.07f};

constexpr MatrixRow TEN_AND_ELEVEN_FIRST_ROW_ZERO = {0.032f, 0.0f, 0.0f, 0.075f};
constexpr MatrixRow TEN_AND_ELEVEN_ROW_ONE = {0.0f, 0.032f, 0.0f, 0.0f};
constexpr MatrixRow TEN_AND_ELEVEN_SECOND_ROW_ZERO = {0.032f, 0.0f, 0.0f, 0.0f};
constexpr MatrixRow TEN_AND_ELEVEN_THIRD_ROW_ZERO = {0.032f, 0.0f, 0.0f, -0.075f};

engine::Matrix4x3rm<float> matrix_of_rows(MatrixRow const& first, MatrixRow const& second, MatrixRow const& third) {
    return {.rows = {first, second, third}};
}

std::shared_ptr<CreationMeshTemplate> load_model_from(engine::JobState* context, char const* model_path) {
    auto* const cache = scene_object_cache_instance.get();
    engine::FilePath path(model_path);
    std::int32_t const options = standard_model_options;
    engine::Vector3<float> const scale = {.x = 0.7692308f, .y = 0.7692308f, .z = 0.7692308f};
    return cache->load_cached_model(context, &path, &options, &scale);
}

}

std::shared_ptr<CreationMeshTemplate> load_bolt_or_nut_model(engine::JobState* context, std::int32_t is_nut, bool is_second_variant) {
    if (is_nut == 0) {
        if (!is_second_variant) {
            return load_model_from(context, "base:data/objects/bolts2/BOLT01.nl2sco");
        }
        return load_model_from(context, "base:data/objects/bolts/rusted/bolt1.3ds");
    }
    if (!is_second_variant) {
        return load_model_from(context, "base:data/objects/bolts2/NUT01.nl2sco");
    }
    return load_model_from(context, "base:data/objects/bolts/rusted/bolt3.3ds");
}

std::shared_ptr<CreationMeshTemplate> load_first_bolt_model(engine::JobState* context) {
    return load_model_from(context, "base:data/objects/bolts2/BOLT01.nl2sco");
}

std::shared_ptr<CreationMeshTemplate> load_first_nut_model(engine::JobState* context) {
    return load_model_from(context, "base:data/objects/bolts2/NUT01.nl2sco");
}

std::shared_ptr<CreationMeshTemplate> load_fourth_nut_model(engine::JobState* context) {
    return load_model_from(context, "base:data/objects/bolts2/NUT02.nl2sco");
}

void build_bolt_geometry_default(engine::JobState* context, CreationMeshBuilder* builder) {
    auto const model = load_model_from(context, "base:data/objects/bolts2/NUT03.nl2sco");
    auto const previous = builder->normalizes_vectors;
    builder->normalizes_vectors = true;
    if (model.get() != nullptr) {
        builder->append_model_with_matrix(model.get(), matrix_of_rows(DEFAULT_FIRST_ROW_ZERO, DEFAULT_FIRST_ROW_ONE, DEFAULT_FIRST_ROW_TWO));
        if (model.get() != nullptr) {
            builder->append_model_with_matrix(model.get(),
                                     matrix_of_rows(DEFAULT_SECOND_ROW_ZERO, DEFAULT_FIRST_ROW_ONE, DEFAULT_SECOND_ROW_TWO));
        }
    }
    builder->normalizes_vectors = previous;
}

void build_bolt_geometry_type_eight(engine::JobState* context, CreationMeshBuilder* builder) {
    auto const model = load_model_from(context, "base:data/objects/bolts2/NUT03.nl2sco");
    auto const previous = builder->normalizes_vectors;
    builder->normalizes_vectors = true;
    if (model.get() != nullptr) {
        builder->append_model_with_matrix(model.get(), matrix_of_rows(EIGHT_FIRST_ROW_ZERO, EIGHT_FIRST_ROW_ONE, EIGHT_FIRST_ROW_TWO));
        if (model.get() != nullptr) {
            builder->append_model_with_matrix(model.get(), matrix_of_rows(EIGHT_SECOND_ROW_ZERO, EIGHT_FIRST_ROW_ONE, EIGHT_SECOND_ROW_TWO));
        }
    }
    builder->normalizes_vectors = previous;
}

void build_bolt_geometry_type_nine(engine::JobState* context, CreationMeshBuilder* builder) {
    auto const model = load_model_from(context, "base:data/objects/bolts2/NUT03.nl2sco");
    auto const previous = builder->normalizes_vectors;
    builder->normalizes_vectors = true;
    if (model.get() != nullptr) {
        builder->append_model_with_matrix(model.get(), matrix_of_rows(NINE_FIRST_ROW_ZERO, NINE_FIRST_ROW_ONE, NINE_FIRST_ROW_TWO));
        if (model.get() != nullptr) {
            builder->append_model_with_matrix(model.get(), matrix_of_rows(NINE_SECOND_ROW_ZERO, NINE_FIRST_ROW_ONE, NINE_FIRST_ROW_TWO));
        }
    }
    builder->normalizes_vectors = previous;
}

void build_bolt_geometry_types_ten_and_eleven(engine::JobState* context, CreationMeshBuilder* builder, bool is_type_ten) {
    auto const offset = is_type_ten ? TEN_AND_ELEVEN_OFFSET : -TEN_AND_ELEVEN_OFFSET;
    auto const model = is_type_ten ? load_model_from(context, "base:data/objects/bolts2/NUT03.nl2sco") : load_model_from(context, "base:data/objects/bolts2/BOLT01.nl2sco");
    auto const previous = builder->normalizes_vectors;
    builder->normalizes_vectors = true;
    auto const depth_row = [](float value) {
        return std::array<float, 4>{0.0f, 0.0f, 0.032f, value};
    };
    if (model.get() != nullptr) {
        engine::Matrix4x3rm<float> first = {
            .rows = {TEN_AND_ELEVEN_FIRST_ROW_ZERO, TEN_AND_ELEVEN_ROW_ONE, depth_row(offset)}};
        builder->append_model_with_matrix(model.get(), first);
        if (model.get() != nullptr) {
            engine::Matrix4x3rm<float> second = {
                .rows = {TEN_AND_ELEVEN_SECOND_ROW_ZERO, TEN_AND_ELEVEN_ROW_ONE, depth_row(-offset)}};
            builder->append_model_with_matrix(model.get(), second);
            if (model.get() != nullptr) {
                engine::Matrix4x3rm<float> third = {
                    .rows = {TEN_AND_ELEVEN_THIRD_ROW_ZERO, TEN_AND_ELEVEN_ROW_ONE, depth_row(offset)}};
                builder->append_model_with_matrix(model.get(), third);
            }
        }
    }
    builder->normalizes_vectors = previous;
}

void build_bolt_geometry_type_twelve(engine::JobState* context, CreationMeshBuilder* builder) {
    auto const model = load_model_from(context, "base:data/objects/bolts2/NUT02.nl2sco");
    if (model.get() == nullptr) {
        return;
    }
    builder->push_matrix();
    builder->translate(0.0f, 0.0f, 0.0f);
    builder->scale(1.3f);
    model.get()->append_model(builder);
    builder->pop_matrix();
}

void build_bolt_geometry_types_five_and_six(engine::JobState* context, CreationMeshBuilder* builder, bool is_type_six) {
    auto* const cache = scene_object_cache_instance.get();
    engine::Vector3<float> const scale = {.x = 0.24f, .y = 0.0168f, .z = 0.24f};
    std::int32_t const options = is_type_six ? washer_six_options : standard_model_options;
    engine::FilePath path("base:data/objects/bolts/washer_round_12.lwo");
    auto const model = cache->load_cached_model(context, &path, &options, &scale);
    if (model.get() == nullptr) {
        return;
    }
    model.get()->append_model(builder);
}

}
