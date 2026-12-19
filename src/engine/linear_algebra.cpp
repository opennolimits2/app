#include "engine/linear_algebra.hpp"

#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <utility>

namespace engine {
template <typename To, typename From>
void convert(Matrix4x3rm<From> const& from, Matrix4x3rm<To>& to) {
    for (std::size_t row = 0; row < from.rows.size(); ++row) {
        for (std::size_t column = 0; column < from.rows[row].size(); ++column) {
            to.rows[row][column] = static_cast<To>(from.rows[row][column]);
        }
    }
}

template void convert<float, double>(Matrix4x3rm<double> const& from, Matrix4x3rm<float>& to);
template void convert<double, float>(Matrix4x3rm<float> const& from, Matrix4x3rm<double>& to);

template <typename To, typename From>
void convert_matrix4x4(Matrix4x4<From> const& from, Matrix4x4<To>& to) {
    for (std::size_t index = 0; index < from.columns.size(); ++index) {
        auto const& column = from.columns[index];
        to.columns[index] = {
            .x = static_cast<To>(column.x),
            .y = static_cast<To>(column.y),
            .z = static_cast<To>(column.z),
            .w = static_cast<To>(column.w),
        };
    }
}

template void convert_matrix4x4<float, double>(Matrix4x4<double> const& from, Matrix4x4<float>& to);
template void convert_matrix4x4<double, float>(Matrix4x4<float> const& from, Matrix4x4<double>& to);

template <typename To, typename From>
void convert_to_matrix4x4(Matrix4x3rm<From> const& from, Matrix4x4<To>& to) {
    auto const& rows = from.rows;
    for (std::size_t column = 0; column < to.columns.size(); ++column) {
        to.columns[column] = {
            .x = static_cast<To>(rows[0][column]),
            .y = static_cast<To>(rows[1][column]),
            .z = static_cast<To>(rows[2][column]),
        };
    }
    to.columns[3].w = 1;
}

template void convert_to_matrix4x4<float, float>(Matrix4x3rm<float> const& from, Matrix4x4<float>& to);
template void convert_to_matrix4x4<float, double>(Matrix4x3rm<double> const& from, Matrix4x4<float>& to);
template void convert_to_matrix4x4<double, float>(Matrix4x3rm<float> const& from, Matrix4x4<double>& to);

void convert_to_matrix4x3rm(Matrix4x4<float> const& from, Matrix4x3rm<float>& to) {
    for (std::size_t column = 0; column < from.columns.size(); ++column) {
        auto const& source = from.columns[column];
        to.rows[0][column] = source.x;
        to.rows[1][column] = source.y;
        to.rows[2][column] = source.z;
    }
}

template <typename Component>
bool invert_matrix4x4(Matrix4x4<Component> const& matrix, Matrix4x4<Component>& inverse) {
    auto const& [first, second, third, fourth] = matrix.columns;
    auto widened = [](Component value) {
        return static_cast<double>(value);
    };
    std::array<std::array<double, 8>, 4> rows = {{
        {widened(first.x), widened(second.x), widened(third.x), widened(fourth.x), 1, 0, 0, 0},
        {widened(first.y), widened(second.y), widened(third.y), widened(fourth.y), 0, 1, 0, 0},
        {widened(first.z), widened(second.z), widened(third.z), widened(fourth.z), 0, 0, 1, 0},
        {widened(first.w), widened(second.w), widened(third.w), widened(fourth.w), 0, 0, 0, 1},
    }};
    for (std::size_t column = 0; column < rows.size(); ++column) {
        auto pivot = column;
        auto largest_magnitude = -1.0;
        for (auto row = column; row < rows.size(); ++row) {
            auto const value = rows[row][column];
            auto const magnitude = std::fabs(value);
            if (magnitude > largest_magnitude && value != 0) {
                pivot = row;
                largest_magnitude = magnitude;
            }
        }
        if (rows[pivot][column] == 0) {
            return false;
        }
        if (pivot != column) {
            std::swap(rows[pivot], rows[column]);
        }
        auto& pivot_row = rows[column];
        auto const reciprocal = 1.0 / pivot_row[column];
        for (auto& element : pivot_row) {
            element = element * reciprocal;
        }
        for (std::size_t row = 0; row < rows.size(); ++row) {
            if (row == column) {
                continue;
            }
            auto& target = rows[row];
            auto const factor = target[column];
            for (std::size_t index = 0; index < target.size(); ++index) {
                target[index] = target[index] - factor * pivot_row[index];
            }
        }
    }
    auto narrowed = [](double value) {
        return static_cast<Component>(value);
    };
    for (std::size_t column = 0; column < inverse.columns.size(); ++column) {
        auto const index = rows.size() + column;
        inverse.columns[column] = {
            .x = narrowed(rows[0][index]),
            .y = narrowed(rows[1][index]),
            .z = narrowed(rows[2][index]),
            .w = narrowed(rows[3][index]),
        };
    }
    return true;
}

template bool invert_matrix4x4<float>(Matrix4x4<float> const& matrix, Matrix4x4<float>& inverse);
template bool invert_matrix4x4<double>(Matrix4x4<double> const& matrix, Matrix4x4<double>& inverse);

void multiply_affine_matrix4x4(Matrix4x4<float> const& left, Matrix4x4<float> const& right, Matrix4x4<float>& result) {
    auto const columns = left.columns;
    auto linear_part = [&](Vector4<float> const& factors) {
        return columns[0] * factors.x + columns[1] * factors.y + columns[2] * factors.z;
    };
    for (std::size_t index = 0; index + 1 < columns.size(); ++index) {
        result.columns[index] = linear_part(right.columns[index]);
    }
    result.columns[3] = columns[3] + linear_part(right.columns[3]);
}

void transform_point_matrix4x3rm(Matrix4x3rm<float> const& matrix, Vector3<float> const& point, Vector3<float>& result) {
    auto const source = point;
    auto transformed = [&](std::array<float, 4> const& row) {
        return row[3] + (row[0] * source.x + source.y * row[1] + row[2] * source.z);
    };
    result.x = transformed(matrix.rows[0]);
    result.y = transformed(matrix.rows[1]);
    result.z = transformed(matrix.rows[2]);
}

void transform_point_matrix4x4(Matrix4x4<float> const& matrix, Vector3<float> const& point, Vector3<float>& result) {
    auto const& columns = matrix.columns;
    auto transformed = columns[3] + columns[0] * point.x + columns[1] * point.y + columns[2] * point.z;
    result = {.x = transformed.x, .y = transformed.y, .z = transformed.z};
}

void rotate_vector_matrix4x4(Matrix4x4<float> const& matrix, Vector3<float> const& vector, Vector3<float>& result) {
    auto const& columns = matrix.columns;
    auto rotated = columns[0] * vector.x + columns[1] * vector.y + columns[2] * vector.z;
    result = {.x = rotated.x, .y = rotated.y, .z = rotated.z};
}

void multiply_matrix4x4(Matrix4x4<float> const& left, Matrix4x4<float> const& right, Matrix4x4<float>& result) {
    auto const columns = left.columns;
    for (std::size_t index = 0; index < columns.size(); ++index) {
        auto const factors = right.columns[index];
        result.columns[index] = columns[0] * factors.x + columns[1] * factors.y + columns[2] * factors.z + columns[3] * factors.w;
    }
}

void multiply_matrix4x4_generic(Matrix4x4<float> const& left, Matrix4x4<float> const& right, Matrix4x4<float>& result) {
    auto const left_values = column_major_values(left);
    auto const right_values = column_major_values(right);
    std::array<float, 16> product;
    for (std::size_t column = 0; column != 4; ++column) {
        auto const* factors = right_values.data() + 4 * column;
        for (std::size_t row = 0; row != 4; ++row) {
            product[4 * column + row] =
                left_values[12 + row] * factors[3] + (left_values[8 + row] * factors[2] + (left_values[row] * factors[0] + left_values[4 + row] * factors[1]));
        }
    }
    result = matrix4x4_from_column_major(product.data());
}

void multiply_affine_matrix4x4_generic(Matrix4x4<float> const& left, Matrix4x4<float> const& right, Matrix4x4<float>& result) {
    auto const left_values = column_major_values(left);
    auto const right_values = column_major_values(right);
    auto result_values = column_major_values(result);
    std::array<float, 12> product;
    for (std::size_t column = 0; column != 4; ++column) {
        auto const* factors = right_values.data() + 4 * column;
        for (std::size_t row = 0; row != 3; ++row) {
            auto const rotated = left_values[8 + row] * factors[2] + (left_values[row] * factors[0] + left_values[4 + row] * factors[1]);
            product[3 * column + row] = column == 3 ? rotated + left_values[12 + row] : rotated;
        }
    }
    for (std::size_t column = 0; column != 4; ++column) {
        for (std::size_t row = 0; row != 3; ++row) {
            result_values[4 * column + row] = product[3 * column + row];
        }
    }
    if (&result != &left && &result != &right) {
        result_values[3] = 0.0f;
        result_values[7] = 0.0f;
        result_values[11] = 0.0f;
        result_values[15] = 1.0f;
    }
    result = matrix4x4_from_column_major(result_values.data());
}

void transform_point_matrix4x4_generic(Matrix4x4<float> const& matrix, Vector3<float> const& point, Vector3<float>& result) {
    auto const& columns = matrix.columns;
    auto const x = point.x;
    auto const y = point.y;
    auto const z = point.z;
    auto const transformed_x = columns[3].x + (columns[2].x * z + (columns[0].x * x + y * columns[1].x));
    auto const transformed_y = columns[3].y + (columns[2].y * z + (columns[0].y * x + y * columns[1].y));
    auto const transformed_z = columns[3].z + (columns[2].z * z + (columns[0].z * x + y * columns[1].z));
    result = {.x = transformed_x, .y = transformed_y, .z = transformed_z};
}

void rotate_vector_matrix4x4_generic(Matrix4x4<float> const& matrix, Vector3<float> const& vector, Vector3<float>& result) {
    auto const& columns = matrix.columns;
    auto const x = vector.x;
    auto const y = vector.y;
    auto const z = vector.z;
    auto const rotated_x = columns[2].x * z + (columns[0].x * x + columns[1].x * y);
    auto const rotated_y = columns[2].y * z + (columns[0].y * x + columns[1].y * y);
    auto const rotated_z = columns[2].z * z + (columns[0].z * x + columns[1].z * y);
    result = {.x = rotated_x, .y = rotated_y, .z = rotated_z};
}

void multiply_double_matrix4x4(Matrix4x4<double> const& left, Matrix4x4<double> const& right, Matrix4x4<double>& result) {
    auto const& columns = left.columns;
    Matrix4x4<double> product;
    for (std::size_t index = 0; index < columns.size(); ++index) {
        auto const factors = right.columns[index];
        product.columns[index] = {
            .x = columns[0].x * factors.x + columns[1].x * factors.y + columns[2].x * factors.z + columns[3].x * factors.w,
            .y = columns[0].y * factors.x + columns[1].y * factors.y + columns[2].y * factors.z + columns[3].y * factors.w,
            .z = columns[0].z * factors.x + columns[1].z * factors.y + columns[2].z * factors.z + columns[3].z * factors.w,
            .w = columns[0].w * factors.x + columns[1].w * factors.y + columns[2].w * factors.z + columns[3].w * factors.w,
        };
    }
    result = product;
}

void cross(Vector3<float> const& left, Vector3<float> const& right, Vector3<float>& result) {
    Vector3<float> const leading = {.x = left.y * right.z, .y = left.z * right.x, .z = left.x * right.y};
    Vector3<float> const trailing = {.x = left.z * right.y, .y = left.x * right.z, .z = left.y * right.x};
    result = leading - trailing;
}

void cross_generic(Vector3<float> const& left, Vector3<float> const& right, Vector3<float>& result) {
    auto const x = right.z * left.y + right.y * -left.z;
    auto const y = right.x * left.z + right.z * -left.x;
    auto const z = left.x * right.y + right.x * -left.y;
    result = {.x = x, .y = y, .z = z};
}

void solve_matrix3x3(Matrix3x3<float> const& matrix, Vector3<float> const& vector, Vector3<float>& solution) {
    auto const& first = matrix.columns[0];
    auto const& second = matrix.columns[1];
    auto const& third = matrix.columns[2];
    auto const a = first.x;
    auto const b = first.y;
    auto const c = first.z;
    auto const d = second.x;
    auto const e = second.y;
    auto const f = second.z;
    auto const g = third.x;
    auto const h = third.y;
    auto const i = third.z;
    auto const cofactor_00 = e * i + h * -f;
    auto const cofactor_01 = c * h + i * -b;
    auto const cofactor_02 = b * f + e * -c;
    auto const cofactor_10 = f * g + i * -d;
    auto const cofactor_11 = a * i + g * -c;
    auto const cofactor_12 = c * d + f * -a;
    auto const cofactor_20 = d * h + g * -e;
    auto const cofactor_21 = b * g + h * -a;
    auto const cofactor_22 = a * e + d * -b;
    auto const determinant = a * cofactor_00 + b * cofactor_10 + c * cofactor_20;
    auto const inverse_determinant = 1.0f / determinant;
    auto const inverse_00 = inverse_determinant * cofactor_00;
    auto const inverse_01 = inverse_determinant * cofactor_01;
    auto const inverse_02 = inverse_determinant * cofactor_02;
    auto const inverse_10 = inverse_determinant * cofactor_10;
    auto const inverse_11 = inverse_determinant * cofactor_11;
    auto const inverse_12 = inverse_determinant * cofactor_12;
    auto const inverse_20 = inverse_determinant * cofactor_20;
    auto const inverse_21 = inverse_determinant * cofactor_21;
    auto const inverse_22 = inverse_determinant * cofactor_22;
    auto const second_term_0 = inverse_01 * vector.y;
    solution.x = inverse_00 * vector.x + second_term_0 + inverse_02 * vector.z;
    auto const second_term_1 = inverse_11 * vector.y;
    solution.y = inverse_10 * vector.x + second_term_1 + inverse_12 * vector.z;
    auto const second_term_2 = inverse_21 * vector.y;
    solution.z = inverse_20 * vector.x + second_term_2 + inverse_22 * vector.z;
}

void multiply_matrix4x4_dispatched(Matrix4x4<float> const& left, Matrix4x4<float> const& right, Matrix4x4<float>& result) {
    multiply_matrix4x4_implementation(left, right, result);
}

void rotate_vector_matrix4x4_dispatched(Matrix4x4<float> const& matrix, Vector3<float> const& vector, Vector3<float>& result) {
    rotate_vector_matrix4x4_implementation(matrix, vector, result);
}

void multiply_affine_matrix4x4_dispatched(Matrix4x4<float> const& left, Matrix4x4<float> const& right, Matrix4x4<float>& result) {
    multiply_affine_matrix4x4_implementation(left, right, result);
}

void concatenate_matrix4x4_dispatched(Matrix4x4<float> const& left, Matrix4x4<float> const& right, Matrix4x4<float>& result) {
    concatenate_matrix4x4_implementation(left, right, result);
}

void transpose_matrix4x4(Matrix4x4<float> const& source, Matrix4x4<float>& destination) {
    auto const copy = source;
    destination.columns = {{
        {copy.columns[0].x, copy.columns[1].x, copy.columns[2].x, copy.columns[3].x},
        {copy.columns[0].y, copy.columns[1].y, copy.columns[2].y, copy.columns[3].y},
        {copy.columns[0].z, copy.columns[1].z, copy.columns[2].z, copy.columns[3].z},
        {copy.columns[0].w, copy.columns[1].w, copy.columns[2].w, copy.columns[3].w},
    }};
}

bool invert_matrix4x4_dispatched(Matrix4x4<float> const& matrix, Matrix4x4<float>& inverse) {
    return invert_matrix4x4(matrix, inverse);
}

void cross_dispatched(Vector3<float> const& left, Vector3<float> const& right, Vector3<float>& result) {
    cross_implementation(left, right, result);
}

void transform_point_matrix4x4_dispatched(Matrix4x4<float> const& matrix, Vector3<float> const& point, Vector3<float>& result) {
    transform_point_matrix4x4_implementation(matrix, point, result);
}

void transform_point_matrix4x3rm_dispatched(Matrix4x3rm<float> const& matrix, Vector3<float> const& point, Vector3<float>& result) {
    transform_point_matrix4x3rm(matrix, point, result);
}

void triangle_normal(Vector3<float> const& first, Vector3<float> const& second, Vector3<float> const& third, Vector3<float>& normal) {
    auto const from_third = second - third;
    auto const from_first = second - first;
    cross_dispatched(from_third, from_first, normal);
    auto length = normal.y * normal.y;
    length = normal.x * normal.x + length;
    length = normal.z * normal.z + length;
    length = std::sqrt(length);
    if (!(length < 0x1p-22f)) {
        auto const scale = 1.0f / length;
        normal = {.x = normal.x * scale, .y = normal.y * scale, .z = normal.z * scale};
        return;
    }
    normal = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
}

bool triangle_normal(Vector3<float> const& first, Vector3<float> const& second, Vector3<float> const& third, Vector3<float>& unit_normal,
                     Vector3<float>& normal) {
    auto const from_third = second - third;
    auto const from_first = second - first;
    cross_dispatched(from_third, from_first, normal);
    auto squared_length = normal.y * normal.y;
    squared_length = normal.x * normal.x + squared_length;
    squared_length = normal.z * normal.z + squared_length;
    if (squared_length > FLT_MIN) {
        auto const scale = static_cast<float>(1.0 / std::sqrt(static_cast<double>(squared_length)));
        unit_normal = {.x = normal.x * scale, .y = normal.y * scale, .z = normal.z * scale};
    }
    return squared_length > FLT_MIN;
}

void quad_normal(Vector3<float> const& first, Vector3<float> const& second, Vector3<float> const& third, Vector3<float> const& fourth,
                 Vector3<float>& normal) {
    cross_dispatched(second - third, second - first, normal);
    Vector3<float> other;
    cross_dispatched(fourth - first, fourth - third, other);
    normal = normalized(other + normal);
}

void look_along(Matrix4x4<double>& view, Vector3<double> const& eye, Vector3<double> const& direction, Vector3<double> const& up) {
    auto const side_x = direction.y * up.z + up.y * -direction.z;
    auto const side_y = -direction.x * up.z - up.x * -direction.z;
    auto const side_z = direction.x * up.y + up.x * -direction.y;
    auto const side_inverse = 1 / std::sqrt(side_x * side_x + side_y * side_y + side_z * side_z);
    auto const side = Vector3<double>{.x = side_x * side_inverse, .y = side_inverse * side_y, .z = side_z * side_inverse};
    auto const upward_x = side.y * direction.z + direction.y * -side.z;
    auto const upward_y = -side.x * direction.z - direction.x * -side.z;
    auto const upward_z = side.x * direction.y + direction.x * -side.y;
    auto const upward_inverse = 1 / std::sqrt(upward_x * upward_x + upward_y * upward_y + upward_z * upward_z);
    auto const upward = Vector3<double>{.x = upward_x * upward_inverse, .y = upward_inverse * upward_y, .z = upward_z * upward_inverse};
    auto const forward_inverse = 1 / length(direction);
    auto const forward = Vector3<double>{.x = direction.x * forward_inverse, .y = direction.y * forward_inverse, .z = direction.z * forward_inverse};
    view.columns = {{
        {side.x, upward.x, -forward.x, 0},
        {side.y, upward.y, -forward.y, 0},
        {side.z, upward.z, -forward.z, 0},
        {-side.z * eye.z - (side.x * eye.x + side.y * eye.y), -upward.z * eye.z - (upward.x * eye.x + upward.y * eye.y), dot(forward, eye), 1},
    }};
}
}
