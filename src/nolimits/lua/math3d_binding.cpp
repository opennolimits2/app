#include "nolimits/lua/math3d_binding.hpp"

#include "engine/linear_algebra.hpp"

#include <cmath>

namespace nolimits::lua {

namespace {

float normalize(Vector3f& vector) {
    auto const size = engine::length(vector);
    vector = {.x = vector.x / size, .y = vector.y / size, .z = vector.z / size};
    return size;
}

void set_vector(Vector3f& vector, float x, float y, float z) {
    vector = {.x = x, .y = y, .z = z};
}

void set_from_vector(Vector3f& vector, Vector3f const& other) {
    vector = other;
}

void add_vector(Vector3f& vector, Vector3f const& other) {
    vector = {.x = vector.x + other.x, .y = vector.y + other.y, .z = vector.z + other.z};
}

void add_scalar(Vector3f& vector, float scalar) {
    vector = {.x = vector.x + scalar, .y = vector.y + scalar, .z = vector.z + scalar};
}

void sub_vector(Vector3f& vector, Vector3f const& other) {
    vector = {.x = vector.x - other.x, .y = vector.y - other.y, .z = vector.z - other.z};
}

void sub_scalar(Vector3f& vector, float scalar) {
    vector = {.x = vector.x - scalar, .y = vector.y - scalar, .z = vector.z - scalar};
}

void mul_vector(Vector3f& vector, Vector3f const& other) {
    vector = {.x = vector.x * other.x, .y = vector.y * other.y, .z = vector.z * other.z};
}

void mul_scalar(Vector3f& vector, float scalar) {
    vector = {.x = vector.x * scalar, .y = vector.y * scalar, .z = vector.z * scalar};
}

Vector3f scaled_vector(Vector3f const& vector, float scalar) {
    return {.x = vector.x * scalar, .y = vector.y * scalar, .z = vector.z * scalar};
}

Vector3f scaled_vector_reversed(float scalar, Vector3f const& vector) {
    return scaled_vector(vector, scalar);
}

Matrix4x4f multiplied(Matrix4x4f const& first, Matrix4x4f const& second) {
    Matrix4x4f result{};
    engine::multiply_matrix4x4_dispatched(first, second, result);
    return result;
}

void init_identity(Matrix4x4f& matrix) {
    matrix.columns = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
}

void init_trans(Matrix4x4f& matrix, float x, float y, float z) {
    matrix.columns = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {x, y, z, 1}}};
}

bool invert(Matrix4x4f& matrix) {
    return engine::invert_matrix4x4_dispatched(matrix, matrix);
}

void mult_right(Matrix4x4f& matrix, Matrix4x4f const& other) {
    engine::multiply_matrix4x4_dispatched(matrix, other, matrix);
}

void mult_left(Matrix4x4f& matrix, Matrix4x4f const& other) {
    engine::multiply_matrix4x4_dispatched(other, matrix, matrix);
}

void mult_vector3x3(Matrix4x4f const& matrix, Vector3f const& input, Vector3f& output) {
    output = matrix.rotate_vector(input);
}

Vector3f trans(Matrix4x4f const& matrix) {
    return {.x = matrix.columns[3].x, .y = matrix.columns[3].y, .z = matrix.columns[3].z};
}

}

void bind_math3d(sol::state& state, sol::table types) {
    types.new_usertype<Vector3f>(
        "vector3f", sol::no_constructor,
        "x", &Vector3f::x, "y", &Vector3f::y, "z", &Vector3f::z,
        "clone", [](Vector3f const& vector) { return vector; },
        "set", sol::overload(&set_vector, &set_from_vector),
        "add", sol::overload(&add_vector, &add_scalar),
        "sub", sol::overload(&sub_vector, &sub_scalar),
        "mul", sol::overload(&mul_vector, &mul_scalar),
        "dot", &engine::dot<float>,
        "length", &engine::length<float>,
        "normalize", &normalize,
        sol::meta_function::addition, [](Vector3f const& first, Vector3f const& second) { return Vector3f{.x = first.x + second.x, .y = first.y + second.y, .z = first.z + second.z}; },
        sol::meta_function::subtraction, [](Vector3f const& first, Vector3f const& second) { return Vector3f{.x = first.x - second.x, .y = first.y - second.y, .z = first.z - second.z}; },
        sol::meta_function::multiplication, sol::overload(&scaled_vector, &scaled_vector_reversed),
        sol::meta_function::division, [](Vector3f const& vector, float scalar) { return Vector3f{.x = vector.x / scalar, .y = vector.y / scalar, .z = vector.z / scalar}; },
        sol::meta_function::unary_minus, [](Vector3f const& vector) { return Vector3f{.x = -vector.x, .y = -vector.y, .z = -vector.z}; });
    types.new_usertype<Vector4f>(
        "vector4f", sol::no_constructor,
        "x", &Vector4f::x, "y", &Vector4f::y, "z", &Vector4f::z, "w", &Vector4f::w,
        "clone", [](Vector4f const& vector) { return vector; });
    types.new_usertype<Matrix4x4f>(
        "matrix4x4f", sol::no_constructor,
        "clone", [](Matrix4x4f const& matrix) { return matrix; },
        "init_identity", &init_identity,
        "init_trans", &init_trans,
        "init_x_rot", &Matrix4x4f::set_rotation_around_x,
        "init_y_rot", &Matrix4x4f::set_rotation_around_y,
        "init_z_rot", &Matrix4x4f::set_rotation_around_z,
        "invert", &invert,
        "mult_right", &mult_right,
        "mult_left", &mult_left,
        "mult_vector3x3", &mult_vector3x3,
        "trans", &trans,
        sol::meta_function::multiplication, &multiplied);
    auto math3d = state.create_named_table("math3d");
    math3d["vector3f"] = [](float x, float y, float z) { return Vector3f{.x = x, .y = y, .z = z}; };
    math3d["vector4f"] = [](float x, float y, float z, float w) { return Vector4f{.x = x, .y = y, .z = z, .w = w}; };
    math3d["matrix4x4f"] = [] { return Matrix4x4f{}; };
}

}
