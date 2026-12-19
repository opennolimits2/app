#include "engine/gltf/value_accessor.hpp"

#include "engine/color.hpp"
#include "engine/gltf/accessor_exception.hpp"
#include "engine/gltf/primitive_accessors.hpp"
#include "engine/gltf_conversion.hpp"
#include "third_party/tinygltf/tinygltf.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace engine::gltf {
namespace {
constexpr std::array<std::uint64_t, 11> COMPONENT_SIZES = {1, 1, 2, 2, 4, 4, 4, 0, 0, 0, 8};

}

template <typename Value>
Value ValueAccessor::sub_decode(std::int32_t expected_component_type, char const* invalid_state, char const* invalid_component_type) {
    if (!valid) {
        throw_accessor_exception(invalid_state);
    }
    if (component_type != expected_component_type) {
        throw_accessor_exception(invalid_component_type);
    }
    auto const offset = cursor;
    auto const next = offset + sizeof(Value);
    if (next > size) {
        throw_accessor_exception("invalid buffer access");
    }
    Value value;
    std::memcpy(&value, data + offset, sizeof(Value));
    cursor = next;
    return value;
}

void ValueAccessor::advance_to_next_element(std::uint64_t consumed) {
    if (byte_stride == 0) {
        return;
    }
    cursor = byte_stride + cursor - consumed;
}

void ValueAccessor::check_decodable(std::int32_t expected_type, char const* invalid_state, char const* invalid_type) const {
    if (!valid) {
        throw_accessor_exception(invalid_state);
    }
    if (type != expected_type) {
        throw_formatted_accessor_exception(invalid_type, type);
    }
}

ValueAccessor::ValueAccessor(tinygltf::Model const& model, tinygltf::Accessor const& accessor) {
    if (accessor.bufferView < 0) {
        return;
    }
    if (model.bufferViews.size() <= static_cast<std::uint64_t>(accessor.bufferView)) {
        return;
    }
    auto const& view = model.bufferViews[accessor.bufferView];
    if (view.buffer < 0) {
        return;
    }
    if (model.buffers.size() <= static_cast<std::uint64_t>(view.buffer)) {
        return;
    }
    auto const& buffer = model.buffers[view.buffer];
    auto const view_end = view.byteOffset + view.byteLength;
    auto const view_end_overflows = view_end < view.byteOffset;
    auto const buffer_size = buffer.data.size();
    if (buffer_size != 0 && !view_end_overflows && view_end <= buffer_size) {
        data = reinterpret_cast<std::byte const*>(buffer.data.data()) + view.byteOffset;
        size = view.byteLength;
        type = accessor.type;
        component_type = accessor.componentType;
        normalized = accessor.normalized;
        valid = true;
    }
    basis = accessor.byteOffset;
    cursor = accessor.byteOffset;
    byte_stride = view.byteStride;
    if (byte_stride != 0) {
        return;
    }
    auto const element_count = [&]() -> std::uint64_t {
        switch (type) {
        case TINYGLTF_TYPE_VEC2:
            return 2;
        case TINYGLTF_TYPE_VEC3:
            return 3;
        case TINYGLTF_TYPE_VEC4:
            return 4;
        case TINYGLTF_TYPE_MAT4:
            return 16;
        case TINYGLTF_TYPE_SCALAR:
            return 1;
        default:
            return 0;
        }
    }();
    if (element_count == 0) {
        throw_formatted_accessor_exception("ValueAccessor: invalid type %d", type);
    }
    auto const valid_component_type =
        (component_type >= TINYGLTF_COMPONENT_TYPE_BYTE && component_type <= TINYGLTF_COMPONENT_TYPE_FLOAT) || component_type == TINYGLTF_COMPONENT_TYPE_DOUBLE;
    if (!valid_component_type) {
        throw_formatted_accessor_exception("ValueAccessor: invalid component type %d", component_type);
    }
    byte_stride = COMPONENT_SIZES[static_cast<std::size_t>(component_type - TINYGLTF_COMPONENT_TYPE_BYTE)] * element_count;
}

std::uint64_t ValueAccessor::sub_decode_ushort() {
    return sub_decode<std::uint16_t>(TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT, "subDecodeUshort: invalid state",
                                     "subDecodeUshort: invalid component type");
}

std::uint64_t ValueAccessor::sub_decode_ubyte() {
    return sub_decode<std::uint8_t>(TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE, "subDecodeUbyte: invalid state", "subDecodeUbyte: invalid component type");
}

std::uint64_t ValueAccessor::sub_decode_uint() {
    return sub_decode<std::uint32_t>(TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT, "subDecodeUint: invalid state",
                                     "subDecodeUint: invalid component type");
}

double ValueAccessor::sub_decode_double() {
    return sub_decode<double>(TINYGLTF_COMPONENT_TYPE_DOUBLE, "subDecodeDouble: invalid state", "subDecodeDouble: invalid component type");
}

float ValueAccessor::sub_decode_float() {
    return sub_decode<float>(TINYGLTF_COMPONENT_TYPE_FLOAT, "subDecodeFloat: invalid state", "subDecodeFloat: invalid component type");
}

float ValueAccessor::decode_scalar_float() {
    check_decodable(TINYGLTF_TYPE_SCALAR, "decodeScalarFloat: invalid state", "decodeScalarFloat: invalid type %d");
    auto const value = sub_decode_float();
    advance_to_next_element(4);
    return value;
}

double ValueAccessor::decode_scalar_double() {
    check_decodable(TINYGLTF_TYPE_SCALAR, "decodeScalarDouble: invalid state", "decodeScalarDouble: invalid type %d");
    auto const value = sub_decode_double();
    advance_to_next_element(8);
    return value;
}

void ValueAccessor::decode_ushort_vec4(std::array<std::uint16_t, 4>& values) {
    check_decodable(TINYGLTF_TYPE_VEC4, "decodeUshort_vec4: invalid state", "decodeUshort_vec4: invalid type %d");
    values[0] = static_cast<std::uint16_t>(sub_decode_ushort());
    values[1] = static_cast<std::uint16_t>(sub_decode_ushort());
    values[2] = static_cast<std::uint16_t>(sub_decode_ushort());
    values[3] = static_cast<std::uint16_t>(sub_decode_ushort());
    advance_to_next_element(8);
}

void ValueAccessor::decode_ubyte_vec4(std::array<std::uint8_t, 4>& values) {
    check_decodable(TINYGLTF_TYPE_VEC4, "decodeUbyte_vec4: invalid state", "decodeUbyte_vec4: invalid type %d");
    values[0] = static_cast<std::uint8_t>(sub_decode_ubyte());
    values[1] = static_cast<std::uint8_t>(sub_decode_ubyte());
    values[2] = static_cast<std::uint8_t>(sub_decode_ubyte());
    values[3] = static_cast<std::uint8_t>(sub_decode_ubyte());
    advance_to_next_element(4);
}

void ValueAccessor::decode_vec4f(Vector4<float>& value) {
    check_decodable(TINYGLTF_TYPE_VEC4, "decodeVec4f: invalid state", "decodeVec4f: invalid type %d");
    value.x = sub_decode_float();
    value.y = sub_decode_float();
    value.z = sub_decode_float();
    value.w = sub_decode_float();
    advance_to_next_element(16);
}

void ValueAccessor::decode_vec3f(Vector3<float>& value) {
    check_decodable(TINYGLTF_TYPE_VEC3, "decodeVec3f: invalid state", "decodeVec3f: invalid type %d");
    value.x = sub_decode_float();
    value.y = sub_decode_float();
    value.z = sub_decode_float();
    advance_to_next_element(12);
}

void ValueAccessor::decode_vec2f(Vector2<float>& value) {
    check_decodable(TINYGLTF_TYPE_VEC2, "decodeVec2f: invalid state", "decodeVec2f: invalid type %d");
    value.x = sub_decode_float();
    value.y = sub_decode_float();
    advance_to_next_element(8);
}

void ValueAccessor::decode_mat4x4f(Matrix4x4<float>& matrix) {
    check_decodable(TINYGLTF_TYPE_MAT4, "decodeMat4x4f: invalid state", "decodeMat4x4f: invalid type %d");
    for (auto& column : matrix.columns) {
        column.x = sub_decode_float();
        column.y = sub_decode_float();
        column.z = sub_decode_float();
        column.w = sub_decode_float();
    }
    advance_to_next_element(64);
}

std::uint64_t ValueAccessor::decode_scalar_ushort() {
    check_decodable(TINYGLTF_TYPE_SCALAR, "decodeScalarUshort: invalid state", "decodeScalarUshort: invalid type %d");
    auto const value = sub_decode_ushort();
    advance_to_next_element(2);
    return value;
}

std::uint64_t ValueAccessor::decode_scalar_ubyte() {
    check_decodable(TINYGLTF_TYPE_SCALAR, "decodeScalarUbyte: invalid state", "decodeScalarUbyte: invalid type %d");
    auto const value = sub_decode_ubyte();
    advance_to_next_element(1);
    return value;
}

std::uint64_t ValueAccessor::decode_scalar_uint() {
    check_decodable(TINYGLTF_TYPE_SCALAR, "decodeScalarUint: invalid state", "decodeScalarUint: invalid type %d");
    auto const value = sub_decode_uint();
    advance_to_next_element(4);
    return value;
}

void ValueAccessor::decode_texcoord(Vector2<float>& value, std::int32_t texcoord_index, std::uint32_t index) {
    place_cursor(index);
    if (type == TINYGLTF_TYPE_VEC2 && component_type == TINYGLTF_COMPONENT_TYPE_FLOAT) {
        decode_vec2f(value);
        return;
    }
    throw_formatted_accessor_exception("unsupported texcoord_%d type=%d or component type=%d", texcoord_index, type,
                                       component_type);
}

void ValueAccessor::decode_color(PackedColor& value, std::int32_t color_index, std::uint32_t index) {
    place_cursor(index);
    if (type == TINYGLTF_TYPE_VEC3 && component_type == TINYGLTF_COMPONENT_TYPE_FLOAT) {
        Vector3<float> components;
        decode_vec3f(components);
        value.set_red_fraction(components.x);
        value.set_green_fraction(components.y);
        value.set_blue_fraction(components.z);
        value.set_alpha_fraction(1.0f);
        return;
    }
    if (type == TINYGLTF_TYPE_VEC4) {
        if (component_type == TINYGLTF_COMPONENT_TYPE_FLOAT) {
            Vector4<float> components;
            decode_vec4f(components);
            value.set_red_fraction(components.x);
            value.set_green_fraction(components.y);
            value.set_blue_fraction(components.z);
            value.set_alpha_fraction(components.w);
            return;
        }
        if (component_type == TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE && normalized) {
            std::array<std::uint8_t, 4> components;
            decode_ubyte_vec4(components);
            value.channels = std::uint32_t{components[0]} | std::uint32_t{components[1]} << 8 | std::uint32_t{components[2]} << 16 |
                             std::uint32_t{components[3]} << 24;
            return;
        }
        if (component_type == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT && normalized) {
            std::array<std::uint16_t, 4> components;
            decode_ushort_vec4(components);
            auto const red = std::uint32_t{components[0]} >> 8;
            auto const green = std::uint32_t{components[1]} >> 8;
            auto const blue = (std::uint32_t{components[2]} << 8) & 0xff0000;
            auto const alpha = std::uint32_t{components[3]} >> 8;
            value.channels = alpha << 24 | blue | green << 8 | red;
            return;
        }
    }
    throw_formatted_accessor_exception("unsupported color_%d type=%d or component type=%d  (normalized=%d)", color_index, type,
                                       component_type, std::int32_t{normalized});
}
}

namespace engine {
bool gltf::ValueAccessor::decode_time_values(std::uint64_t count, std::vector<double>& times) {
    times.clear();
    times.reserve(count);
    auto previous = 0.0;
    auto first = true;
    for (std::uint64_t index = 0; index != count; ++index) {
        double time;
        if (component_type == TINYGLTF_COMPONENT_TYPE_FLOAT) {
            time = decode_scalar_float();
        } else if (component_type == TINYGLTF_COMPONENT_TYPE_DOUBLE) {
            time = decode_scalar_double();
        } else {
            gltf::throw_accessor_exception("normalized scalar component type not implemented");
        }
        times.push_back(time);
        if (time < 0.0) {
            return false;
        }
        if (!first && time <= previous) {
            return false;
        }
        previous = time;
        first = false;
    }
    return true;
}

void gltf::ValueAccessor::decode_vec4_values(std::uint64_t count, std::vector<Vector4<float>>& values) {
    values.resize(count);
    for (auto& value : values) {
        if (component_type != TINYGLTF_COMPONENT_TYPE_FLOAT) {
            gltf::throw_accessor_exception("normalized vector4 component type not implemented");
        }
        decode_vec4f(value);
    }
}

void gltf::ValueAccessor::decode_vec3_values(std::uint64_t count, std::vector<Vector3<float>>& values) {
    values.resize(count);
    for (auto& value : values) {
        if (component_type != TINYGLTF_COMPONENT_TYPE_FLOAT) {
            gltf::throw_accessor_exception("normalized vector3 component type not implemented");
        }
        decode_vec3f(value);
    }
}
}

namespace engine::gltf {
namespace {
constexpr float BYTE_RANGE = 255.0f;

constexpr float UNSIGNED_SHORT_RANGE = 65535.0f;
}

void ValueAccessor::place_cursor(std::uint32_t index) {
    if (byte_stride == 0) {
        throw_accessor_exception("ValueAccessor: invalid stride");
    }
    cursor = byte_stride * index + basis;
}

void ValueAccessor::decode_vec3_attribute(std::uint32_t index, Vector3<float>& value, char const* unsupported) {
    place_cursor(index);
    if (type != TINYGLTF_TYPE_VEC3 || component_type != TINYGLTF_COMPONENT_TYPE_FLOAT) {
        throw_formatted_accessor_exception(unsupported, type, component_type);
    }
    decode_vec3f(value);
}

void ValueAccessor::decode_weights(std::uint32_t index, GltfVertex& vertex) {
    place_cursor(index);
    if (type == TINYGLTF_TYPE_VEC4) {
        if (component_type == TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE) {
            std::array<std::uint8_t, 4> components;
            decode_ubyte_vec4(components);
            vertex.influences[0].weight = static_cast<float>(components[0]) / BYTE_RANGE;
            vertex.influences[1].weight = static_cast<float>(components[1]) / BYTE_RANGE;
            vertex.influences[2].weight = static_cast<float>(components[2]) / BYTE_RANGE;
            vertex.influences[3].weight = static_cast<float>(components[3]) / BYTE_RANGE;
            return;
        }
        if (component_type == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT) {
            std::array<std::uint16_t, 4> components;
            decode_ushort_vec4(components);
            vertex.influences[0].weight = static_cast<float>(components[0]) / UNSIGNED_SHORT_RANGE;
            vertex.influences[1].weight = static_cast<float>(components[1]) / UNSIGNED_SHORT_RANGE;
            vertex.influences[2].weight = static_cast<float>(components[2]) / UNSIGNED_SHORT_RANGE;
            vertex.influences[3].weight = static_cast<float>(components[3]) / UNSIGNED_SHORT_RANGE;
            return;
        }
        if (component_type == TINYGLTF_COMPONENT_TYPE_FLOAT) {
            Vector4<float> components;
            decode_vec4f(components);
            vertex.influences[0].weight = components.x;
            vertex.influences[1].weight = components.y;
            vertex.influences[2].weight = components.z;
            vertex.influences[3].weight = components.w;
            return;
        }
    }
    throw_formatted_accessor_exception("unsupported weights_0 type=%d or component type=%d", type, component_type);
}

void ValueAccessor::decode_joints(std::uint32_t index, GltfVertex& vertex) {
    place_cursor(index);
    vertex.influences[0].bone = -1;
    vertex.influences[1].bone = -1;
    vertex.influences[2].bone = -1;
    vertex.influences[3].bone = -1;
    if (type == TINYGLTF_TYPE_VEC4) {
        if (component_type == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT) {
            std::array<std::uint16_t, 4> components;
            decode_ushort_vec4(components);
            vertex.influences[0].bone = components[0];
            vertex.influences[1].bone = components[1];
            vertex.influences[2].bone = components[2];
            vertex.influences[3].bone = components[3];
            return;
        }
        if (component_type == TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE) {
            std::array<std::uint8_t, 4> components;
            decode_ubyte_vec4(components);
            vertex.influences[0].bone = components[0];
            vertex.influences[1].bone = components[1];
            vertex.influences[2].bone = components[2];
            vertex.influences[3].bone = components[3];
            return;
        }
    }
    throw_formatted_accessor_exception("unsupported joints_0 type=%d or component type=%d", type, component_type);
}
}
