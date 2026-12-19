#include "engine/angle.hpp"
#include "engine/matrix.hpp"
#include "nolimits/segment_mesh.hpp"
#include "engine/scalar_math.hpp"

#include <array>
#include <bit>
#include <cfloat>
#include <cmath>
#include <cstdint>

namespace nolimits {

namespace {

constexpr std::array<std::uint32_t, 8> UP_FRACTIONS = {0x3de38e39u, 0x3e638e39u, 0x3eaaaaabu, 0x3ee38e39u, 0x3f0e38e4u, 0x3f2aaaabu, 0x3f471c72u, 0x3f638e39u};

float column_dot(engine::Matrix4x3rm<float> const& matrix, engine::Vector3<float> const* axis) {
    return matrix.rows[0][1] * axis->x + matrix.rows[1][1] * axis->y + matrix.rows[2][1] * axis->z;
}

}

float roll_search_up(engine::Vector3<float> const* start, engine::Vector3<float> const* end, engine::Vector3<float> const* axis) {
    auto scale = 1.0f;
    auto center = 0.0f;
    for (std::int32_t pass = 0; pass != 4; ++pass) {
        auto const spread = engine::radians(180.0) / static_cast<double>(scale);
        auto const lower = static_cast<float>(static_cast<double>(center) - spread);
        auto const upper = static_cast<float>(spread + static_cast<double>(center));
        auto const delta_x = end->x - start->x;
        auto const delta_y = end->y - start->y;
        auto const delta_z = end->z - start->z;
        auto const horizontal = std::sqrt(delta_x * delta_x + delta_z * delta_z);
        auto const pitch = std::atan2(delta_y, horizontal);
        auto const yaw = std::atan2(-delta_x, -delta_z);
        engine::Matrix4x3rm<float> base;
        base.set_rotation_around_y(yaw);
        base.rotate_locally_around_x(pitch);
        auto const step = upper - lower;
        auto zero = 0.0f;
        auto best_angle = step * zero + lower;
        auto candidate = base;
        candidate.rotate_locally_around_z(-step * zero - lower);
        auto best_dot = column_dot(candidate, axis);
        best_angle = best_dot > -FLT_MAX ? best_angle : zero;
        best_dot = std::fmax(best_dot, -FLT_MAX);
        for (auto const bits : UP_FRACTIONS) {
            auto const fraction = std::bit_cast<float>(bits);
            auto const angle = step * fraction + lower;
            candidate = base;
            candidate.rotate_locally_around_z(-step * fraction - lower);
            auto const dot = column_dot(candidate, axis);
            auto const better = dot > best_dot;
            best_angle = better ? angle : best_angle;
            best_dot = better ? dot : best_dot;
        }
        auto const final_angle = step + lower;
        candidate = base;
        candidate.rotate_locally_around_z(-final_angle);
        auto const final_dot = column_dot(candidate, axis);
        center = final_dot > best_dot ? final_angle : best_angle;
        scale = scale + 10.0f;
    }
    return static_cast<float>(engine::wrap_radians(static_cast<double>(center), true));
}

float roll_search_down(engine::Vector3<float> const* start, engine::Vector3<float> const* end, engine::Vector3<float> const* axis) {
    auto scale = 1.0f;
    auto best_angle = 0.0f;
    for (std::int32_t pass = 0; pass != 4; ++pass) {
        auto const spread = engine::radians(180.0) / static_cast<double>(scale);
        auto const lower = static_cast<float>(static_cast<double>(best_angle) - spread);
        auto const upper = static_cast<float>(spread + static_cast<double>(best_angle));
        auto const step = upper - lower;
        auto best_dot = -FLT_MAX;
        best_angle = 0.0f;
        for (std::int32_t index = 0; index != 10; ++index) {
            auto const candidate_angle = static_cast<float>(index) / 9.0f * step + lower;
            auto const delta_x = end->x - start->x;
            auto const delta_y = end->y - start->y;
            auto const delta_z = end->z - start->z;
            auto const horizontal = std::sqrt(delta_x * delta_x + delta_z * delta_z);
            auto const pitch = std::atan2(delta_y, horizontal);
            auto const yaw = std::atan2(-delta_x, -delta_z);
            engine::Matrix4x3rm<float> matrix;
            matrix.set_rotation_around_y(yaw);
            matrix.rotate_locally_around_x(pitch);
            auto const reference = std::atan2(matrix.rows[0][1], -matrix.rows[2][1]);
            auto const difference = static_cast<float>(engine::wrap_radians(static_cast<double>(candidate_angle - reference), true));
            if (!(difference == 0.0f)) {
                auto const negated = -difference;
                matrix.rotate_locally_around_z(delta_y < 0.0f ? negated : difference);
            }
            matrix.rows[0][3] = end->x;
            matrix.rows[1][3] = end->y;
            matrix.rows[2][3] = end->z;
            auto const dot = column_dot(matrix, axis);
            auto const better = dot > best_dot;
            best_angle = better ? candidate_angle : best_angle;
            best_dot = better ? dot : best_dot;
        }
        scale = scale + 10.0f;
    }
    return static_cast<float>(engine::wrap_radians(static_cast<double>(best_angle), true));
}

}
