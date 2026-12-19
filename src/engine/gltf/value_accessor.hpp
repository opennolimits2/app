#pragma once

#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"
#include "third_party/tinygltf/tinygltf.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct PackedColor;
}

namespace engine::gltf {
struct GltfVertex;

struct ValueAccessor {
    std::byte const* data = nullptr;
    std::uint64_t size = 0;
    std::uint64_t basis = 0;
    std::uint64_t cursor = 0;
    std::uint64_t byte_stride = 0;
    std::int32_t type = 0;
    std::int32_t component_type = 0;
    bool normalized = false;
    bool valid = false;

    ValueAccessor() = default;
    ValueAccessor(tinygltf::Model const& model, tinygltf::Accessor const& accessor);
    std::uint64_t sub_decode_ushort();
    std::uint64_t sub_decode_ubyte();
    std::uint64_t sub_decode_uint();
    double sub_decode_double();
    float sub_decode_float();
    float decode_scalar_float();
    double decode_scalar_double();
    void decode_ushort_vec4(std::array<std::uint16_t, 4>& values);
    void decode_ubyte_vec4(std::array<std::uint8_t, 4>& values);
    void decode_vec4f(Vector4<float>& value);
    void decode_vec3f(Vector3<float>& value);
    void decode_vec2f(Vector2<float>& value);
    void decode_mat4x4f(Matrix4x4<float>& matrix);
    std::uint64_t decode_scalar_ushort();
    std::uint64_t decode_scalar_ubyte();
    std::uint64_t decode_scalar_uint();
    bool decode_time_values(std::uint64_t count, std::vector<double>& times);
    void decode_vec4_values(std::uint64_t count, std::vector<Vector4<float>>& values);
    void decode_vec3_values(std::uint64_t count, std::vector<Vector3<float>>& values);
    void advance_to_next_element(std::uint64_t consumed);
    void check_decodable(std::int32_t expected_type, char const* invalid_state, char const* invalid_type) const;
    void place_cursor(std::uint32_t index);
    void decode_vec3_attribute(std::uint32_t index, Vector3<float>& value, char const* unsupported);
    void decode_weights(std::uint32_t index, GltfVertex& vertex);
    void decode_joints(std::uint32_t index, GltfVertex& vertex);
    void decode_texcoord(Vector2<float>& value, std::int32_t texcoord_index, std::uint32_t index);
    void decode_color(PackedColor& value, std::int32_t color_index, std::uint32_t index);

private:
    template <typename Value>
    Value sub_decode(std::int32_t expected_component_type, char const* invalid_state, char const* invalid_component_type);
};
}
