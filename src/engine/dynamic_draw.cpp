#include "engine/dynamic_draw.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/shader.hpp"
#include "engine/shader_execution.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <new>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::int32_t VERTEX_ALIGNMENT_MASK = 0x1f;
constexpr std::int32_t VERTEX_ALIGNMENT_BLOCKS_MASK = 0x1e0;
constexpr std::int32_t VERTEX_ALIGNMENT = 0x20;
constexpr std::uint32_t MINIMUM_VERTEX_CAPACITY = 3;
constexpr std::uint32_t MAXIMUM_PRIMITIVE_BYTES = 0xb0;
constexpr float CHANNEL_DIVISOR = 255.0f;

}

std::uint8_t* DynamicDraw::advance_vertex() {
    auto const type = primitive_type;
    if (type == DynamicPrimitiveType::none) {
        return cursor;
    }
    if (primitive_count == primitive_capacity) {
        end_primitives();
        begin_primitives(type);
    }
    auto const vertex_start = static_cast<std::uint64_t>(vertex_count);
    auto const vertex_stride = static_cast<std::uint32_t>(vertex_size);
    auto* const vertex = cursor + vertex_start;
    auto const next_offset = vertex_count + vertex_stride;
    vertex_count = next_offset;
    if (next_offset == primitive_size) {
        primitive_count += 1;
        vertex_count = 0;
        cursor = vertex + vertex_stride;
    }
    return vertex;
}

void DynamicDraw::write_position(std::uint8_t* vertex, float x, float y, float z) const {
    if (position_components == 0) {
        return;
    }
    std::memcpy(vertex, &x, sizeof(float));
    std::memcpy(vertex + 4, &y, sizeof(float));
    std::memcpy(vertex + 8, &z, sizeof(float));
    if (position_components == 2) {
        auto const homogeneous = 1.0f;
        std::memcpy(vertex + 12, &homogeneous, sizeof(float));
    }
}

namespace {

void convert_packed_to_float_color(DynamicDraw& buffer) {
    buffer.current_color_type = VertexColorFormat::none;
    auto const packed = buffer.packed_color;
    buffer.float_color.x = static_cast<float>(packed & 0xff) / CHANNEL_DIVISOR;
    buffer.float_color.y = static_cast<float>((packed >> 8) & 0xff) / CHANNEL_DIVISOR;
    buffer.float_color.z = static_cast<float>((packed >> 16) & 0xff) / CHANNEL_DIVISOR;
    buffer.float_color.w = static_cast<float>(packed >> 24) / CHANNEL_DIVISOR;
}

void convert_float_to_packed_color(DynamicDraw& buffer) {
    buffer.current_color_type = VertexColorFormat::none;
    PackedColor color{.channels = buffer.packed_color};
    color.set_red_fraction(buffer.float_color.x);
    color.set_green_fraction(buffer.float_color.y);
    color.set_blue_fraction(buffer.float_color.z);
    color.set_alpha_fraction(buffer.float_color.w);
    buffer.packed_color = color.channels;
}

}

void DynamicDraw::write_attributes(std::uint8_t* vertex) {
    if (has_normal) {
        std::memcpy(vertex + normal_offset, normal.data(), sizeof(normal));
    }
    if (color_type != VertexColorFormat::none) {
        if (color_type == VertexColorFormat::packed) {
            if (current_color_type == VertexColorFormat::floating_point) {
                convert_float_to_packed_color(*this);
            }
            auto* const color = vertex + color_offset;
            color[0] = static_cast<std::uint8_t>(packed_color);
            color[1] = static_cast<std::uint8_t>(packed_color >> 8);
            color[2] = static_cast<std::uint8_t>(packed_color >> 16);
            color[3] = static_cast<std::uint8_t>(packed_color >> 24);
        } else {
            if (current_color_type == VertexColorFormat::packed) {
                convert_packed_to_float_color(*this);
            }
            std::memcpy(vertex + color_offset, &float_color, sizeof(float_color));
        }
    }
    if (first_texcoord_components != 0) {
        std::memcpy(vertex + first_texcoord_offset, first_texcoord.data(), first_texcoord_components * sizeof(float));
    }
    if (second_texcoord_components != 0) {
        std::memcpy(vertex + second_texcoord_offset, second_texcoord.data(), second_texcoord_components * sizeof(float));
    }
}

void DynamicDraw::vertex(float x, float y, float z) {
    auto* const vertex = advance_vertex();
    write_position(vertex, x, y, z);
    write_attributes(vertex);
}

void DynamicDraw::vertex_at(float const* position) {
    auto* const vertex = advance_vertex();
    write_position(vertex, position[0], position[1], position[2]);
    write_attributes(vertex);
}

void DynamicDraw::configure_vertex_format(DynamicVertexFlag requested) {
    vertex_size = 0;
    std::int32_t offset = 0;
    if (has_flag(requested, DynamicVertexFlag::position)) {
        position_components = 1;
        offset = 0xc;
        vertex_size = offset;
    } else if (has_flag(requested, DynamicVertexFlag::position_with_w)) {
        position_components = 2;
        offset = 0x10;
        vertex_size = offset;
    } else {
        position_components = 0;
    }
    if (has_flag(requested, DynamicVertexFlag::normal)) {
        normal_offset = offset;
        offset += 0xc;
        vertex_size = offset;
        has_normal = true;
    } else {
        has_normal = false;
    }
    if (has_flag(requested, DynamicVertexFlag::packed_color)) {
        color_type = VertexColorFormat::packed;
        color_offset = offset;
        offset += 4;
        vertex_size = offset;
        if (has_flag(requested, DynamicVertexFlag::float_color)) {
            throw_runtime_exception("invalid vertex format");
        }
    } else if (has_flag(requested, DynamicVertexFlag::float_color)) {
        color_type = VertexColorFormat::floating_point;
        color_offset = offset;
        offset += 0x10;
        vertex_size = offset;
    } else {
        color_type = VertexColorFormat::none;
    }
    if (has_flag(requested, DynamicVertexFlag::first_texcoord_four)) {
        first_texcoord_components = 4;
        first_texcoord_offset = offset;
        offset += 0x10;
        vertex_size = offset;
        if (has_flag(requested, DynamicVertexFlag::first_texcoord_two)) {
            throw_runtime_exception("invalid vertex format");
        }
    } else if (has_flag(requested, DynamicVertexFlag::first_texcoord_two)) {
        first_texcoord_components = 2;
        first_texcoord_offset = offset;
        offset += 8;
        vertex_size = offset;
    } else {
        first_texcoord_components = 0;
    }
    if (has_flag(requested, DynamicVertexFlag::second_texcoord_four)) {
        second_texcoord_components = 4;
        second_texcoord_offset = offset;
        offset += 0x10;
        vertex_size = offset;
        if (has_flag(requested, DynamicVertexFlag::second_texcoord_two)) {
            throw_runtime_exception("invalid vertex format");
        }
    } else if (has_flag(requested, DynamicVertexFlag::second_texcoord_two)) {
        second_texcoord_components = 2;
        second_texcoord_offset = offset;
        offset += 8;
        vertex_size = offset;
    } else {
        second_texcoord_components = 0;
    }
    if (has_flag(requested, DynamicVertexFlag::aligned) && (offset & VERTEX_ALIGNMENT_MASK) != 0) {
        offset = (offset & VERTEX_ALIGNMENT_BLOCKS_MASK) + VERTEX_ALIGNMENT;
        vertex_size = offset;
    }
    vertex_flags = requested;
}

std::uint32_t maximum_primitive_size() {
    return MAXIMUM_PRIMITIVE_BYTES;
}

DynamicDraw::DynamicDraw() {
    register_renderer_object();
}

DynamicDraw::~DynamicDraw() {
    unregister_renderer_object();
}

void DynamicDraw::set_storage_limit(std::uint32_t limit) {
    storage_limit = limit;
    vertex_capacity = std::min<std::uint32_t>(limit / 4, UINT16_MAX);
    if (vertex_capacity <= MINIMUM_VERTEX_CAPACITY) {
        Tools::intern_error("Not enough space to hold one quad");
    }
    triangle_capacity = vertex_capacity / 3;
}

void DynamicDraw::prepare(Shader* new_shader, DynamicVertexFlag const* vertex_flags) {
    auto& buffer = *this;
    buffer.shader = new_shader;
    if (buffer.primitive_type != DynamicPrimitiveType::none) {
        return;
    }
    if (*vertex_flags != buffer.vertex_flags) {
        buffer.configure_vertex_format(*vertex_flags);
    }
    auto const required = static_cast<std::uint64_t>(buffer.vertex_size) * 4;
    if (buffer.storage.size() < required) {
        buffer.storage.resize(required);
    }
    buffer.cursor = buffer.storage.data();
}

std::uint8_t* DynamicDraw::advance_primitive() {
    auto& buffer = *this;
    auto const type = buffer.primitive_type;
    if (type == DynamicPrimitiveType::none) {
        return buffer.cursor;
    }
    auto primitive_count = buffer.primitive_count;
    if (primitive_count == buffer.primitive_capacity) {
        buffer.end_primitives();
        buffer.begin_primitives(type);
        primitive_count = buffer.primitive_count;
    }
    auto* const primitive = buffer.cursor;
    buffer.primitive_count = primitive_count + 1;
    buffer.vertex_count = 0;
    buffer.cursor = primitive + buffer.primitive_size;
    return primitive;
}

DynamicDraw* begin_dynamic_draw(RendererContext* context, Shader* shader, DynamicVertexFlag const* flags) {
    if (shader == nullptr) {
        throw_runtime_exception("Cannot draw dynamic with NULL render state");
    }
    ASSERT(current_dynamic_draw_helper == nullptr);
    if (!has_flag(shader->setup.flags, ShaderFlag::screen_space)) {
        throw_runtime_exception("Cannot draw dynamic with incompatible render state");
    }
    shader->flush_if_pending(context);
    auto& owner = dynamic_draw_helper_owner();
    if (owner == nullptr) {
        owner = Renderer::instance()->create_dynamic_draw();
    }
    auto* const helper = owner.get();
    auto const requested = *flags;
    if (has_flag(requested, DynamicVertexFlag::float_color)) {
        if (!has_flag(shader->setup.flags, ShaderFlag::float_color)) {
            throw_runtime_exception("Cannot draw dynamic: Incompatible color format. Render state does not have COLOR4F flag");
        }
    } else if (has_flag(requested, DynamicVertexFlag::packed_color) && has_flag(shader->setup.flags, ShaderFlag::float_color)) {
        throw_runtime_exception("Cannot draw dynamic: Incompatible color format. Render state has COLOR4F flag");
    }
    helper->prepare(shader, &requested);
    helper->context = context;
    current_dynamic_draw_helper = helper;
    return helper;
}

void end_dynamic_draw(DynamicDraw* dynamic_draw) {
    dynamic_draw->context = nullptr;
    auto& current = current_dynamic_draw_helper;
    ASSERT(current == dynamic_draw);
    current = nullptr;
}

void end_scoped_dynamic_draw(DynamicDraw** scope) {
    auto* const draw = *scope;
    if (draw == nullptr) {
        return;
    }
    end_dynamic_draw(draw);
    *scope = nullptr;
}

OwnedDynamicDraw& dynamic_draw_helper_owner() {
    static OwnedDynamicDraw owner;
    return owner;
}

void DynamicDraw::draw_fullscreen_depth_triangle(gui::Size target_size) {
    auto const& flags = RendererStaticFlags::instance();
    auto corners = Vector4<float>{.x = 1.0f, .y = -1.0f, .z = 1.0f, .w = -1.0f};
    if (flags.frame_latency_control_available) {
        auto const horizontal = -1.0f / static_cast<float>(target_size.width);
        auto const vertical = 1.0f / static_cast<float>(target_size.height);
        corners = {.x = vertical + 1.0f, .y = vertical + -1.0f, .z = horizontal + 1.0f, .w = horizontal + -1.0f};
    }
    auto const clockwise = flags.front_face_clockwise;
    auto const near_corner_x = corners.w;
    auto const near_corner_y = corners.y;
    auto const far_x = corners.z + (corners.z - corners.w);
    auto const far_y = corners.x + (corners.x - corners.y);
    begin_primitives(DynamicPrimitiveType::triangles);
    if (clockwise) {
        vertex(far_x, near_corner_y, 1.0f);
        vertex(near_corner_x, near_corner_y, 1.0f);
        vertex(near_corner_x, far_y, 1.0f);
    } else {
        vertex(near_corner_x, far_y, 1.0f);
        vertex(near_corner_x, near_corner_y, 1.0f);
        vertex(far_x, near_corner_y, 1.0f);
    }
    end_primitives();
}

void DynamicDraw::draw_fullscreen_triangle(gui::Size target_size, gui::Size texture_size, gui::Rect const* viewport) {
    auto const viewport_x = viewport->x;
    auto const texture_width = texture_size.width;
    auto const left = viewport_x != 0 ? static_cast<float>(viewport_x) / static_cast<float>(texture_width) : 0.0f;
    auto const right_edge = viewport->width + viewport_x;
    auto const right_fraction = static_cast<float>(right_edge) / static_cast<float>(texture_width);
    auto const right = right_edge == texture_width ? 1.0f : right_fraction;
    float bottom = 0;
    float top = 0;
    auto const& flags = RendererStaticFlags::instance();
    if (flags.texture_origin_upper_left) {
        auto const texture_height = texture_size.height;
        auto const viewport_y = viewport->y;
        auto const remaining = texture_height - (viewport->height + viewport_y);
        auto const height = static_cast<float>(texture_height);
        auto const remaining_fraction = static_cast<float>(remaining) / height;
        bottom = remaining == 0 ? 0.0f : remaining_fraction;
        auto const top_fraction = static_cast<float>(texture_height - viewport_y) / height;
        top = viewport_y == 0 ? 1.0f : top_fraction;
    } else {
        auto const viewport_y = viewport->y;
        auto const bottom_edge = viewport->height + viewport_y;
        auto const texture_height = texture_size.height;
        auto const bottom_fraction = static_cast<float>(bottom_edge) / static_cast<float>(texture_height);
        bottom = bottom_edge == texture_height ? 1.0f : bottom_fraction;
        auto const top_fraction = static_cast<float>(viewport_y) / static_cast<float>(texture_height);
        top = viewport_y == 0 ? 0.0f : top_fraction;
    }
    auto corners = Vector4<float>{.x = -1.0f, .y = 1.0f, .z = 1.0f, .w = -1.0f};
    if (flags.frame_latency_control_available) {
        auto const horizontal = -1.0f / static_cast<float>(target_size.width);
        auto const vertical = 1.0f / static_cast<float>(target_size.height);
        corners = {.x = vertical + -1.0f, .y = vertical + 1.0f, .z = horizontal + 1.0f, .w = horizontal + -1.0f};
    }
    auto const clockwise = flags.front_face_clockwise;
    auto const far_x = corners.z + (corners.z - corners.w);
    auto const far_y = corners.y + (corners.y - corners.x);
    auto const far_u = right + (right - left);
    auto const far_v = bottom + (bottom - top);
    auto const near_corner_x = corners.w;
    auto const near_corner_y = corners.x;
    auto const third_and_fourth = Vector2<float>{.x = 0.0f, .y = 1.0f};
    begin_primitives(DynamicPrimitiveType::triangles);
    if (clockwise) {
        first_texcoord = {far_u, top, third_and_fourth.x, third_and_fourth.y};
        vertex(far_x, near_corner_y, 1.0f);
        first_texcoord = {left, top, third_and_fourth.x, third_and_fourth.y};
        vertex(near_corner_x, near_corner_y, 1.0f);
        first_texcoord = {left, far_v, third_and_fourth.x, third_and_fourth.y};
        vertex(near_corner_x, far_y, 1.0f);
    } else {
        first_texcoord = {left, far_v, third_and_fourth.x, third_and_fourth.y};
        vertex(near_corner_x, far_y, 1.0f);
        first_texcoord = {left, top, third_and_fourth.x, third_and_fourth.y};
        vertex(near_corner_x, near_corner_y, 1.0f);
        first_texcoord = {far_u, top, third_and_fourth.x, third_and_fourth.y};
        vertex(far_x, near_corner_y, 1.0f);
    }
    end_primitives();
}

void DynamicDraw::draw_billboard(std::array<Vector3<float>, 4> const& corners, Vector4<float> const& upper, Vector4<float> const& lower) {
    float_color = {upper.x, upper.y, upper.z, upper.w};
    current_color_type = VertexColorFormat::floating_point;
    first_texcoord = {0.0f, 0.0f, 0.0f, 1.0f};
    vertex_at(&corners[0].x);
    first_texcoord = {1.0f, 0.0f, 0.0f, 1.0f};
    vertex_at(&corners[1].x);
    float_color = {lower.x, lower.y, lower.z, lower.w};
    current_color_type = VertexColorFormat::floating_point;
    first_texcoord = {0.0f, 1.0f, 0.0f, 1.0f};
    vertex_at(&corners[2].x);
    first_texcoord = {1.0f, 1.0f, 0.0f, 1.0f};
    vertex_at(&corners[3].x);
}
}
