#include "engine/collada/scene_conversion.hpp"

#include "engine/allege.hpp"
#include "engine/collada/matrix_transform.hpp"
#include "engine/collada/rotate_transform.hpp"
#include "engine/collada/scale_transform.hpp"
#include "engine/collada/translate_transform.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/node.hpp"
#include "engine/quaternion.hpp"
#include "engine/scalar_math.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

namespace engine::collada {
namespace {
constexpr std::size_t DECOMPOSITION_CANDIDATES = 8;

Matrix4x4<double> identity_matrix() {
    return {{{
        {.x = 1, .y = 0, .z = 0, .w = 0},
        {.x = 0, .y = 1, .z = 0, .w = 0},
        {.x = 0, .y = 0, .z = 1, .w = 0},
        {.x = 0, .y = 0, .z = 0, .w = 1},
    }}};
}

bool local_matrix(Transform* transform, Matrix4x4<double>& matrix) {
    if (auto* const matrix_transform = transform->as_matrix_transform()) {
        matrix = matrix4x4_from_column_major(matrix_transform->values.data());
        return true;
    }
    if (auto* const rotate_transform = transform->as_rotate_transform()) {
        auto const angle = rotate_transform->values[3];
        if (angle == 0) {
            return false;
        }
        auto const sine = std::sin(engine::radians(angle) * 0.5);
        auto const cosine = std::cos(engine::radians(angle) * 0.5);
        Quaternion<double> const rotation = {.x = sine * rotate_transform->values[0],
                                             .y = sine * rotate_transform->values[1],
                                             .z = sine * rotate_transform->values[2],
                                             .w = cosine};
        rotation.to_matrix4x4(matrix);
        return true;
    }
    if (auto* const translate_transform = transform->as_translate_transform()) {
        auto const x = translate_transform->values[0];
        auto const y = translate_transform->values[1];
        auto const z = translate_transform->values[2];
        if (x == 0 && y == 0 && z == 0) {
            return false;
        }
        matrix = identity_matrix();
        matrix.columns[3] = {.x = x, .y = y, .z = z, .w = 1};
        return true;
    }
    if (auto* const scale_transform = transform->as_scale_transform()) {
        auto const x = scale_transform->values[0];
        auto const y = scale_transform->values[1];
        auto const z = scale_transform->values[2];
        if (x == 1 && y == 1 && z == 1) {
            return false;
        }
        matrix = {{{
            {.x = x, .y = 0, .z = 0, .w = 0},
            {.x = 0, .y = y, .z = 0, .w = 0},
            {.x = 0, .y = 0, .z = z, .w = 0},
            {.x = 0, .y = 0, .z = 0, .w = 1},
        }}};
        return true;
    }
    return false;
}

template <typename Key>
std::int32_t find_key_time(std::vector<Key> const& keys, std::int32_t count, double time) {
    for (std::int32_t index = 0; index < count; ++index) {
        if (keys[index].time == time) {
            return index;
        }
    }
    return -1;
}

void divide_column(Vector4<double>& column, double length) {
    if (std::fabs(length) >= smallest_divisor_magnitude) {
        column.x = column.x / length;
        column.y = column.y / length;
        column.z = column.z / length;
    }
}

float decomposition_error(Matrix4x4<double> const& rebuilt, Matrix4x4<double> const& source) {
    auto const& left = rebuilt.columns;
    auto const& right = source.columns;
    auto const first = std::fabs(left[0].x - right[0].x) + std::fabs(left[1].x - right[1].x) + std::fabs(left[2].x - right[2].x);
    auto const second = std::fabs(left[0].y - right[0].y) + std::fabs(left[1].y - right[1].y) + std::fabs(left[2].y - right[2].y);
    auto const third = std::fabs(left[0].z - right[0].z) + std::fabs(left[1].z - right[1].z) + std::fabs(left[2].z - right[2].z);
    auto const first_rounded = static_cast<float>(first);
    auto const second_rounded = static_cast<float>(second + static_cast<double>(first_rounded));
    return static_cast<float>(third + static_cast<double>(second_rounded));
}

Quaternion<float> relative_rotation(engine::Node const* node, Quaternion<float> const& rotation, std::int32_t count) {
    auto const& keys = node->rotation_keys;
    Quaternion<float> accumulated = {.x = 0, .y = 0, .z = 0, .w = 1};
    if (count >= 1) {
        accumulated = keys[0].key.rotation;
        for (std::int32_t index = 1; index < count; ++index) {
            accumulated = keys[index].key.rotation.product(accumulated);
        }
    }
    Quaternion<float> const inverse = {.x = -accumulated.x, .y = -accumulated.y, .z = -accumulated.z, .w = accumulated.w};
    auto relative = rotation.product(inverse);
    relative.normalize();
    if (relative.w < 0) {
        relative = {.x = -relative.x, .y = -relative.y, .z = -relative.z, .w = -relative.w};
    }
    return relative;
}
}

void combined_transform(std::vector<std::unique_ptr<Transform>> const* transforms, Matrix4x4<double>* result) {
    *result = identity_matrix();
    auto const count = transforms->size();
    for (std::size_t index = 0; index < count; ++index) {
        auto* const transform = (*transforms)[index].get();
        if (transform == nullptr) {
            continue;
        }
        Matrix4x4<double> local;
        if (!local_matrix(transform, local)) {
            continue;
        }
        if (index == 0) {
            *result = local;
        } else {
            multiply_double_matrix4x4(*result, local, *result);
        }
    }
}

void set_key_frames_from_matrix(Matrix4x4<double> const* matrix, engine::Node* node, double time) {
    auto const& source = matrix->columns;
    std::array<Quaternion<double>, DECOMPOSITION_CANDIDATES> rotations;
    std::array<Vector3<double>, DECOMPOSITION_CANDIDATES> scales;
    float best_error = 0;
    std::int32_t best_index = -1;
    for (std::size_t index = 0; index < DECOMPOSITION_CANDIDATES; ++index) {
        auto scale_x = std::sqrt(source[0].x * source[0].x + source[0].y * source[0].y + source[0].z * source[0].z);
        auto scale_y = std::sqrt(source[1].x * source[1].x + source[1].y * source[1].y + source[1].z * source[1].z);
        auto scale_z = std::sqrt(source[2].x * source[2].x + source[2].y * source[2].y + source[2].z * source[2].z);
        scales[index] = {.x = scale_x, .y = scale_y, .z = scale_z};
        if ((index & 1) != 0) {
            scale_x = -scale_x;
            scales[index].x = scale_x;
        }
        if ((index & 2) != 0) {
            scale_y = -scale_y;
            scales[index].y = scale_y;
        }
        if ((index & 4) != 0) {
            scale_z = -scale_z;
            scales[index].z = scale_z;
        }
        Matrix4x4<double> normalized = {{{
            {.x = source[0].x, .y = source[0].y, .z = source[0].z, .w = 0},
            {.x = source[1].x, .y = source[1].y, .z = source[1].z, .w = 0},
            {.x = source[2].x, .y = source[2].y, .z = source[2].z, .w = 0},
            {.x = 0, .y = 0, .z = 0, .w = 1},
        }}};
        divide_column(normalized.columns[0], scale_x);
        divide_column(normalized.columns[1], scale_y);
        divide_column(normalized.columns[2], scale_z);
        rotations[index].set_from_matrix4x4(normalized);
        auto const x_axis = normalized.rotate_vector({.x = 1, .y = 0, .z = 0});
        auto const y_axis = normalized.rotate_vector({.x = 0, .y = 1, .z = 0});
        auto const z_axis = normalized.rotate_vector({.x = 0, .y = 0, .z = 1});
        auto const first = x_axis.y * y_axis.z + y_axis.y * -x_axis.z;
        auto const second = x_axis.z * y_axis.x + y_axis.z * -x_axis.x;
        auto const third = x_axis.x * y_axis.y + y_axis.x * -x_axis.y;
        auto const handedness = first * z_axis.x + second * z_axis.y + third * z_axis.z;
        if (!(handedness > 0)) {
            continue;
        }
        auto rebuilt = normalized;
        rebuilt.scale_locally(scale_x, scale_y, scale_z);
        auto const error = decomposition_error(rebuilt, *matrix);
        if (best_error > error || best_index == -1) {
            best_error = error;
            best_index = static_cast<std::int32_t>(index);
        }
    }
    auto const chosen = best_index == -1 ? 0 : best_index;
    auto const chosen_scale = scales[chosen];
    auto const chosen_rotation = rotations[chosen];
    Quaternion<float> const rotation = {.x = static_cast<float>(chosen_rotation.x),
                                        .y = static_cast<float>(chosen_rotation.y),
                                        .z = static_cast<float>(chosen_rotation.z),
                                        .w = static_cast<float>(chosen_rotation.w)};

    auto const rotation_count = static_cast<std::int32_t>(node->rotation_keys.size());
    if (rotation_count == 0) {
        node->resize_rotation_keys(1, false);
        node->flags |= NodeFlag::rotation_keys_invalid;
        auto& key = node->rotation_keys[0];
        key.key.set_from_rotation(rotation);
        key.time = time;
    } else if (auto const found = find_key_time(node->rotation_keys, rotation_count, time); found >= 0) {
        ASSERT(time == 0);
        node->flags |= NodeFlag::rotation_keys_invalid;
        node->rotation_keys[found].key.set_from_rotation(rotation);
    } else {
        ASSERT(node->rotation_keys[rotation_count - 1].time < time);
        auto const relative = relative_rotation(node, rotation, rotation_count);
        node->resize_rotation_keys(rotation_count + 1, false);
        node->flags |= NodeFlag::rotation_keys_invalid;
        auto& key = node->rotation_keys[rotation_count];
        key.key.set_from_rotation(relative);
        key.time = time;
    }

    Vector3<float> const translation = {.x = static_cast<float>(source[3].x),
                                        .y = static_cast<float>(source[3].y),
                                        .z = static_cast<float>(source[3].z)};
    auto const translation_count = static_cast<std::int32_t>(node->translation_keys.size());
    if (translation_count == 0) {
        node->resize_translation_keys(1, false);
        node->flags |= NodeFlag::translation_keys_invalid;
        auto& key = node->translation_keys[0];
        key.value = translation;
        key.time = time;
    } else if (auto const found = find_key_time(node->translation_keys, translation_count, time); found >= 0) {
        ASSERT(time == 0);
        node->flags |= NodeFlag::translation_keys_invalid;
        node->translation_keys[found].value = translation;
    } else {
        ASSERT(node->translation_keys[translation_count - 1].time < time);
        node->resize_translation_keys(translation_count + 1, false);
        node->flags |= NodeFlag::translation_keys_invalid;
        auto& key = node->translation_keys[translation_count];
        key.value = translation;
        key.time = time;
    }

    Vector3<float> const scale = {.x = static_cast<float>(chosen_scale.x),
                                  .y = static_cast<float>(chosen_scale.y),
                                  .z = static_cast<float>(chosen_scale.z)};
    auto const scale_count = static_cast<std::int32_t>(node->scale_keys.size());
    if (scale_count == 0) {
        node->resize_scale_keys(1, false);
        node->flags |= NodeFlag::scale_keys_invalid;
        auto& key = node->scale_keys[0];
        key.value = scale;
        key.time = time;
    } else if (auto const found = find_key_time(node->scale_keys, scale_count, time); found >= 0) {
        ASSERT(time == 0);
        node->flags |= NodeFlag::scale_keys_invalid;
        node->scale_keys[found].value = scale;
    } else {
        ASSERT(node->scale_keys[scale_count - 1].time < time);
        node->resize_scale_keys(scale_count + 1, false);
        node->flags |= NodeFlag::scale_keys_invalid;
        auto& key = node->scale_keys[scale_count];
        key.value = scale;
        key.time = time;
    }
}
}
