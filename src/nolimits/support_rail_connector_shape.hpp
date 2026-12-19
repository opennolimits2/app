#pragma once

#include "engine/matrix.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct JobState;
}

namespace nolimits {
struct FinalRenderCreateRascInput;

struct RecomputeShapeNoCaptures {};

struct RecomputeShapeFloatAndFlag {
    float value;
    bool thick;
};

struct RecomputeShapeMatrixCaptures {
    bool special_connector;
    bool double_connector;
    engine::Matrix4x3rm<float> matrix;
    float tube_width;
    float tube_height;
    bool trailing_flag;
};

struct RecomputeShapeFlagAndMatrix {
    bool double_connector;
    engine::Matrix4x3rm<float> matrix;
};

struct RecomputeShapeSizeFlagMatrix {
    double size;
    bool dive_style;
    engine::Matrix4x3rm<float> matrix;
    bool band_m_style;
    bool tube_spine;

    void recompute_shape_dive_clamp(engine::JobState* context, FinalRenderCreateRascInput* input, char const* first_dive, char const* second_dive,
                                    char const* third_dive, char const* first_plain, char const* second_plain, char const* third_plain) const;
};

struct RecomputeShapeFourMatrices {
    std::array<engine::Matrix4x3rm<float>, 4> matrices;
};

struct RecomputeShapeValuesAndMatrix {
    float tube_width;
    float tube_length;
    engine::Matrix4x3rm<float> matrix;
    float tube_height;
};

struct RecomputeShapeMatrix {
    engine::Matrix4x3rm<float> matrix;
};

struct RecomputeShapeClampMatrix {
    engine::Matrix4x3rm<float> matrix;
    bool band_m_style;
    bool tube_spine;
};

template <auto recompute_shape, typename Captures = RecomputeShapeNoCaptures>
struct RecomputeShapeLambda {
    [[no_unique_address]] Captures captures;

    void operator()(engine::JobState& job, FinalRenderCreateRascInput& input) const {
        recompute_shape(captures, &job, &input);
    }
};
}
