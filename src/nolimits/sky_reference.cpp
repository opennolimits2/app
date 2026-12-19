#include "nolimits/sky_reference.hpp"

#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/render_moving_object.hpp"
#include "engine/shader_program.hpp"
#include "engine/standard_mesh.hpp"
#include "nolimits/park_destruction.hpp"
#include "nolimits/park_environment.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
SkyReference::~SkyReference() = default;

namespace {
constexpr auto dome_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::no_shadow_receive |
                              engine::ShaderProgramOption::no_shadow_cast | engine::ShaderProgramOption::no_pixel_clip |
                              engine::ShaderProgramOption::no_depth_write | engine::ShaderProgramOption::linear_shading |
                              engine::ShaderProgramOption::linear_rgb_to_gamma;

constexpr std::uint32_t dome_extended_options = 0x800;

constexpr std::uint16_t dome_texture_flags = 5;

constexpr std::size_t FACE_COUNT = 6;

struct DomeVertex {
    float x;
    float y;
    float z;
    float u;
    float v;
};

void write_vertex(engine::Vertex& vertex, DomeVertex const& source) {
    vertex.position = {.x = source.x, .y = source.y, .z = source.z};
    vertex.texture_coordinates[0] = {.x = source.u, .y = source.v};
}

engine::FilePath const* face_path(std::size_t face, bool upper_half, engine::FilePath const& first, engine::FilePath const& second,
                                engine::FilePath const& third, engine::FilePath const& fourth, engine::FilePath const& fifth,
                                engine::FilePath const& sixth) {
    switch (face) {
    case 0:
        return upper_half ? nullptr : &second;
    case 1:
        return &first;
    case 2:
        return &third;
    case 3:
        return &fifth;
    case 4:
        return &sixth;
    default:
        return &fourth;
    }
}

engine::IntrusivePointer<engine::Material> create_face_material(engine::FilePath const& path) {
    auto material = engine::Material::create();
    auto program = engine::make_shader_program();
    program->options |= dome_options;
    program->extended_options |= dome_extended_options;
    program->render_path = engine::RenderPath::forward;
    program->set_constant_color(1.0f, 1.0f, 1.0f);
    program->set_constant_alpha(1.0f);
    auto* const unit = program->tex_unit(0);
    unit->texture_flags |= dome_texture_flags;
    unit->internal_format = engine::TextureColorSpace::srgb;
    unit->set_tc_gen_base();
    unit->set_map(path);
    unit->wrap_mode = engine::WrapMode::clamp;
    program->shader_core.assign("result.rgb = tex0; result.a = -1;");
    material->set_shader_program(program);
    return material;
}
}

void SkyReference::load_dome(engine::JobState& job, bool upper_half, bool rotate_up_down, engine::FilePath const& first_face, engine::FilePath const& second_face,
                               engine::FilePath const& third_face, engine::FilePath const& fourth_face, engine::FilePath const& fifth_face,
                               engine::FilePath const& sixth_face, std::int32_t render_layers, float radius, float horizon) {
    object.reset();
    std::array<engine::IntrusivePointer<engine::RefObject>, FACE_COUNT> faces{};
    std::int32_t used = 0;
    auto const upper = 1.0f - horizon;
    auto const scaled_horizon = horizon * -2.0f;
    auto const lower = scaled_horizon * radius + radius;
    auto const negative_radius = -radius;
    auto const side_v = upper_half ? upper : 0.0f;
    auto const side_bottom = upper_half ? lower : negative_radius;
    for (std::size_t face = 0; face < FACE_COUNT; ++face) {
        auto const* const path = face_path(face, upper_half, first_face, second_face, third_face, fourth_face, fifth_face, sixth_face);
        if (path == nullptr || path->text.empty()) {
            continue;
        }
        auto const material = create_face_material(*path);
        faces[face] = engine::IntrusivePointer<engine::RefObject>::retained(material.get());
        ++used;
    }
    if (used <= 0) {
        return;
    }
    engine::IntrusivePointer<engine::Model> model{new engine::Model()};
    auto mesh = engine::create_standard_mesh();
    model->add_mesh(mesh.get());
    mesh->faces.resize_faces(used * 2, false);
    mesh->resize_vertices(used * 4, false);
    mesh->clear_vertices();
    mesh->fill_vertex_colors(0xffffffff);
    auto const flag_high = rotate_up_down ? 1.0f : 0.0f;
    auto const flag_low = rotate_up_down ? 0.0f : 1.0f;
    std::int32_t next_vertex = 0;
    std::int32_t next_triangle = 0;
    auto const begin_face = [&](engine::RefObject* material) {
        model->add_material(material, true);
        auto* const vertices = mesh->vertices.data() + next_vertex;
        return vertices;
    };
    auto const add_quad = [&](engine::RefObject* material) {
        mesh->set_triangle(next_triangle, next_vertex, next_vertex + 1, next_vertex + 2, material);
        mesh->set_triangle(next_triangle + 1, next_vertex, next_vertex + 2, next_vertex + 3, material);
        next_triangle += 2;
        next_vertex += 4;
    };
    if (auto* const material = faces[0].get(); material != nullptr) {
        auto* const vertices = begin_face(material);
        write_vertex(vertices[0], {-radius, -radius, radius, 0.0f, flag_high});
        write_vertex(vertices[1], {radius, -radius, radius, flag_low, 0.0f});
        write_vertex(vertices[2], {radius, -radius, -radius, 1.0f, flag_low});
        write_vertex(vertices[3], {-radius, -radius, -radius, flag_high, 1.0f});
        add_quad(material);
    }
    if (auto* const material = faces[1].get(); material != nullptr) {
        auto* const vertices = begin_face(material);
        write_vertex(vertices[0], {radius, radius, radius, flag_low, 1.0f});
        write_vertex(vertices[1], {-radius, radius, radius, 0.0f, flag_low});
        write_vertex(vertices[2], {-radius, radius, -radius, flag_high, 0.0f});
        write_vertex(vertices[3], {radius, radius, -radius, 1.0f, flag_high});
        add_quad(material);
    }
    if (auto* const material = faces[2].get(); material != nullptr) {
        auto* const vertices = begin_face(material);
        write_vertex(vertices[0], {-radius, radius, -radius, 0.0f, 1.0f});
        write_vertex(vertices[1], {-radius, side_bottom, -radius, 0.0f, side_v});
        write_vertex(vertices[2], {radius, side_bottom, -radius, 1.0f, side_v});
        write_vertex(vertices[3], {radius, radius, -radius, 1.0f, 1.0f});
        add_quad(material);
    }
    if (auto* const material = faces[3].get(); material != nullptr) {
        auto* const vertices = begin_face(material);
        write_vertex(vertices[0], {-radius, radius, radius, 0.0f, 1.0f});
        write_vertex(vertices[1], {-radius, side_bottom, radius, 0.0f, side_v});
        write_vertex(vertices[2], {-radius, side_bottom, -radius, 1.0f, side_v});
        write_vertex(vertices[3], {-radius, radius, -radius, 1.0f, 1.0f});
        add_quad(material);
    }
    if (auto* const material = faces[4].get(); material != nullptr) {
        auto* const vertices = begin_face(material);
        write_vertex(vertices[0], {radius, radius, -radius, 0.0f, 1.0f});
        write_vertex(vertices[1], {radius, side_bottom, -radius, 0.0f, side_v});
        write_vertex(vertices[2], {radius, side_bottom, radius, 1.0f, side_v});
        write_vertex(vertices[3], {radius, radius, radius, 1.0f, 1.0f});
        add_quad(material);
    }
    if (auto* const material = faces[5].get(); material != nullptr) {
        auto* const vertices = begin_face(material);
        write_vertex(vertices[0], {radius, radius, radius, 0.0f, 1.0f});
        write_vertex(vertices[1], {radius, side_bottom, radius, 0.0f, side_v});
        write_vertex(vertices[2], {-radius, side_bottom, radius, 1.0f, side_v});
        write_vertex(vertices[3], {-radius, radius, radius, 1.0f, 1.0f});
        add_quad(material);
    }
    mesh->faces.resize_faces(next_triangle, true);
    mesh->resize_vertices(next_vertex, true);
    mesh->invalidate(engine::MeshInvalidationFlag::geometry | engine::MeshInvalidationFlag::materials);
    model->create_mesh_node(mesh.get());
    model->update_material_list();
    engine::ShaderFlag const shader_flags{};
    engine::GameObjectFlag const object_flags{};
    object.reset(new engine::RenderMovingObject(job, &shader_flags, &object_flags, model.get()));
    object->set_render_layers(static_cast<std::uint32_t>(render_layers));
}
}
