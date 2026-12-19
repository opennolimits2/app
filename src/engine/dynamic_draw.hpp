#pragma once

#include "engine/flags.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct RendererContext;
struct Shader;

namespace gui {
struct Rect;
struct Size;
}

enum class DynamicPrimitiveType : std::uint8_t {
    none = 0,
    triangles = 1,
    quads = 2,
    lines = 3,
    points = 4,
    triangle_strip = 5,
};

enum class DynamicVertexFlag : std::uint16_t {
    position = 0x1,
    position_with_w = 0x2,
    normal = 0x4,
    packed_color = 0x8,
    float_color = 0x10,
    first_texcoord_two = 0x20,
    second_texcoord_two = 0x40,
    first_texcoord_four = 0x80,
    second_texcoord_four = 0x100,
    aligned = 0x200,
    sorted_by_state = 0x400,
};

}

template <>
inline constexpr bool is_flag_enum<engine::DynamicVertexFlag> = true;

namespace engine {

enum class VertexColorFormat : std::uint8_t {
    none = 0,
    packed = 1,
    floating_point = 2,
};

struct ColoredVertex {
    Vector3<float> position;
    std::uint32_t color = 0;
};

struct DynamicDraw {
    RendererContext* context = nullptr;
    std::uint8_t* cursor = nullptr;
    Shader* shader = nullptr;
    std::vector<std::uint8_t> storage;
    std::uint32_t primitive_capacity = 0;
    DynamicVertexFlag vertex_flags{};
    DynamicPrimitiveType primitive_type = DynamicPrimitiveType::none;
    std::uint8_t position_components = 0;
    std::uint8_t first_texcoord_components = 0;
    std::uint8_t second_texcoord_components = 0;
    bool has_normal = false;
    VertexColorFormat color_type = VertexColorFormat::none;
    std::int32_t normal_offset = 0;
    std::int32_t color_offset = 0;
    std::int32_t first_texcoord_offset = 0;
    std::int32_t second_texcoord_offset = 0;
    std::array<float, 4> first_texcoord{};
    std::array<float, 4> second_texcoord{};
    std::array<float, 3> normal{};
    Vector4<float> float_color = {.x = 1.0f, .y = 1.0f, .z = 1.0f, .w = 1.0f};
    std::uint32_t packed_color = 0xffffffff;
    std::uint32_t primitive_count = 0;
    std::uint32_t vertex_count = 0;
    std::int32_t vertex_size = 0;
    std::uint32_t primitive_size = 0;
    std::uint32_t storage_limit = 0;
    std::uint32_t vertex_capacity = 0;
    std::uint32_t triangle_capacity = 0;
    VertexColorFormat current_color_type = VertexColorFormat::none;

    DynamicDraw();
    virtual ~DynamicDraw();
    virtual void begin_primitives(DynamicPrimitiveType primitive) = 0;
    virtual void end_primitives() = 0;
    void set_storage_limit(std::uint32_t limit);
    void configure_vertex_format(DynamicVertexFlag requested);
    void prepare(Shader* new_shader, DynamicVertexFlag const* vertex_flags);
    void vertex(float x, float y, float z);
    void vertex_at(float const* position);
    std::uint8_t* advance_primitive();
    void draw_fullscreen_triangle(gui::Size target_size, gui::Size texture_size, gui::Rect const* viewport);
    void draw_fullscreen_depth_triangle(gui::Size target_size);
    void draw_billboard(std::array<Vector3<float>, 4> const& corners, Vector4<float> const& upper, Vector4<float> const& lower);

private:
    std::uint8_t* advance_vertex();
    void write_position(std::uint8_t* vertex, float x, float y, float z) const;
    void write_attributes(std::uint8_t* vertex);
};

using OwnedDynamicDraw = std::unique_ptr<DynamicDraw>;

std::uint32_t maximum_primitive_size();

inline DynamicDraw* current_dynamic_draw_helper = nullptr;
OwnedDynamicDraw& dynamic_draw_helper_owner();
inline std::uint64_t rendered_index_count = 0;
DynamicDraw* begin_dynamic_draw(RendererContext* context, Shader* shader, DynamicVertexFlag const* flags);
void end_dynamic_draw(DynamicDraw* dynamic_draw);
void end_scoped_dynamic_draw(DynamicDraw** scope);
}
