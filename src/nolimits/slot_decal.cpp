#include "nolimits/slot_decal.hpp"

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/entity.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/pixel_format.hpp"
#include "engine/scene_model.hpp"
#include "engine/shader_program.hpp"
#include "engine/texture.hpp"
#include "engine/texture_flag.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_doubles.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/creation_mesh_builder_scope.hpp"
#include "nolimits/final_render_dynamic_single_object.hpp"
#include "nolimits/final_render_projected_decal_moving_object.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/track_segment_build.hpp"
#include "nolimits/track_slot_build.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace nolimits {
bool SlotDecal::read(engine::XMLTagElement const* tag, engine::FilePath const& directory) {
    std::string text;
    if (tag->get_tag_text("texture", text)) {
        directory.resolve_relative(engine::FilePath(text), texture);
    }
    if (tag->get_tag_text("mesh", text)) {
        directory.resolve_relative(engine::FilePath(text), mesh);
    }
    if (texture.text.empty()) {
        return false;
    }
    if (tag->get_tag_text("mode", text)) {
        if (text == "planar") {
            mode = SlotDecalMode::planar;
        } else if (text == "mesh") {
            mode = SlotDecalMode::mesh;
        } else if (text == "projected") {
            mode = SlotDecalMode::projected;
        } else {
            return false;
        }
    }
    double value = 0;
    auto const has_width = tag->get_tag_double("width", value);
    if (has_width) {
        width = static_cast<float>(value);
    }
    auto const has_height = tag->get_tag_double("height", value);
    if (has_height) {
        height = static_cast<float>(value);
    }
    if (tag->get_tag_double("maxdist", value)) {
        default_maximum_distance = false;
        maximum_distance = std::fmax(static_cast<float>(value), 0.0f);
    }
    if (tag->get_tag_double("alpha", value)) {
        alpha = static_cast<float>(value);
    }
    alpha = alpha > 0.0f ? std::fmin(alpha, 1.0f) : 0.0f;
    tag->get_bool_attribute("nocompress", uncompressed);
    if (!has_width || !has_height) {
        return false;
    }
    auto const has_depth = tag->get_tag_double("depth", value);
    if (has_depth) {
        depth = static_cast<float>(value);
    }
    if (mode == SlotDecalMode::mesh && mesh.text.empty()) {
        return false;
    }
    if (mode == SlotDecalMode::projected && !has_depth) {
        return false;
    }
    if (mode != SlotDecalMode::mesh && !mesh.text.empty()) {
        return false;
    }
    if (mode != SlotDecalMode::projected && has_depth) {
        return false;
    }
    auto const* const matrix_tag = tag->find_tag_element("matrix");
    if (matrix_tag == nullptr) {
        return false;
    }
    std::array<double, 12> values{};
    if (!engine::decode_tag_doubles(matrix_tag, static_cast<std::int32_t>(values.size()), values.data())) {
        return false;
    }
    for (std::size_t index = 0; index < values.size(); ++index) {
        transform.rows[index / 4][index % 4] = static_cast<float>(values[index]);
    }
    diffuse_decal_mode = tag->find_tag_element("diffusedecalmode") != nullptr;
    debug_box = tag->find_tag_element("debugbox") != nullptr;
    return true;
}

void SlotDecal::read_all(engine::XMLTagElement const* parent, engine::FilePath const& directory, std::vector<SlotDecal>& decals) {
    auto decal_tags = parent->tag_elements("decal");
    while (auto const* const decal_tag = decal_tags.next()) {
        SlotDecal decal;
        if (decal.read(decal_tag, directory)) {
            decals.push_back(std::move(decal));
        }
    }
}

void SlotDecal::set_frame(engine::Vector3<float> const& origin, engine::Vector3<float> const& first_axis, engine::Vector3<float> const& second_axis,
                          engine::Vector3<float> const& third_axis, float extent) {
    auto const position = origin + third_axis * extent;
    transform = engine::Matrix4x3rm<float>::identity();
    transform.rows[0] = {first_axis.x, second_axis.x, third_axis.x, position.x};
    transform.rows[1] = {first_axis.y, second_axis.y, third_axis.y, position.y};
    transform.rows[2] = {first_axis.z, second_axis.z, third_axis.z, position.z};
}

namespace {
constexpr auto decal_program_options =
    engine::ShaderProgramOption::no_shadow_cast | engine::ShaderProgramOption::linear_shading | engine::ShaderProgramOption::linear_rgb_to_gamma;

constexpr auto diffuse_decal_program_options = decal_program_options | engine::ShaderProgramOption::no_depth_write;

constexpr auto material_program_options = engine::ShaderProgramOption::diffuse | engine::ShaderProgramOption::specular |
                                          engine::ShaderProgramOption::shininess;

constexpr auto decal_texture_flags =
    engine::TextureFlag::mipmaps | engine::clamped_texture_flags | engine::TextureFlag::fill_border_alpha | engine::TextureFlag::srgb;

constexpr auto PROGRAM_SPECULAR_COMPONENT = 0.1f;

constexpr auto PROJECTED_DECAL_DISTANCE_FACTOR = 250.0f;

std::uint32_t alpha_byte(float alpha) {
    if (!(alpha > 0.0f)) {
        return 0;
    }
    if (alpha >= 1.0f) {
        return 0xff;
    }
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(alpha * 255.0f + 0.5f));
}

void resolve_path(engine::FilePath& destination, engine::FilePath const& path, engine::FilePath const& base_directory) {
    if (path.text[0] == '/' || path.protocol_separator() != -1) {
        destination.assign(path);
        return;
    }
    destination.assign(base_directory);
    destination.append_path(path);
}

void assign_material_to_entries(engine::MeshBase* mesh, engine::Material* material) {
    auto* const first_container = mesh->node_container();
    auto const count = first_container->face_count();
    if (count < 1) {
        return;
    }
    for (std::int32_t index = 0; index != count; ++index) {
        auto* const container = mesh->node_container();
        auto* const entry = container->face(index);
        entry->material = engine::IntrusivePointer<engine::RefObject>::retained(material);
    }
}
}

engine::IntrusivePointer<engine::Entity> SlotDecal::build_attachment_entity(engine::JobState* job_state, PathTable* table,
                                                                        engine::FilePath const* base_directory) const {
    engine::IntrusivePointer<engine::Entity> entity;
    engine::IntrusivePointer<engine::Model> render_model;
    engine::IntrusivePointer<engine::MeshBase> secondary;
    auto const material = engine::Material::create();
    engine::FilePath texture_path;
    if (!(width > 0.0f) || !(height > 0.0f)) {
        return entity;
    }
    if (mode == SlotDecalMode::projected && !(depth > 0.0f)) {
        return entity;
    }
    if (texture.text.empty()) {
        return entity;
    }
    base_directory->resolve_relative(texture, texture_path);
    if (texture_path.text.empty()) {
        return entity;
    }
    auto texture_flags = uncompressed ? decal_texture_flags | engine::TextureFlag::no_compress : decal_texture_flags;
    auto const decal_texture = engine::load_texture(*job_state, texture_path, engine::PixelFormat::rgba8, &texture_flags, nullptr);
    if (decal_texture == nullptr || decal_texture->size.width == 0 || decal_texture->size.height == 0) {
        return entity;
    }
    engine::Vector2<float> uv_scale = {.x = 0.5f, .y = 0.5f};
    if (keep_texture_aspect) {
        auto const texture_aspect = static_cast<float>(decal_texture->size.width) / static_cast<float>(decal_texture->size.height);
        auto const decal_aspect = width / height;
        if (texture_aspect != decal_aspect) {
            if (texture_aspect > decal_aspect) {
                uv_scale.y = texture_aspect / decal_aspect * 0.5f;
            } else {
                uv_scale.x = decal_aspect / texture_aspect * 0.5f;
            }
        }
    }
    if (mode == SlotDecalMode::projected) {
        engine::AxisAlignedBoundingBox const box = {.center = {.x = 0.0f, .y = 0.0f, .z = -(depth * 0.5f)},
                                                    .half_extents = {.x = width * 0.5f, .y = height * 0.5f, .z = depth * 0.5f}};
        auto const distance = default_maximum_distance ? std::max({width, height, depth}) * PROJECTED_DECAL_DISTANCE_FACTOR : maximum_distance;
        ProjectedDecal decal = {.texture = decal_texture, .box = box, .uv_scale = uv_scale, .alpha = alpha, .debug_box = debug_box};
        entity = engine::IntrusivePointer<engine::Entity>(new FinalRenderProjectedDecalMovingObject(std::move(decal), diffuse_decal_mode, distance));
        return entity;
    }
    auto const program = engine::make_shader_program();
    if (diffuse_decal_mode) {
        program->render_path = engine::RenderPath::diffuse_decal;
        program->options |= diffuse_decal_program_options;
        program->set_constant_color(1.0f, 1.0f, 1.0f);
    } else {
        program->options |= decal_program_options;
        program->set_color_from_standard_lighting();
    }
    program->set_alpha_from_vertex();
    program->specular_color = {.x = PROGRAM_SPECULAR_COMPONENT, .y = PROGRAM_SPECULAR_COMPONENT, .z = PROGRAM_SPECULAR_COMPONENT};
    program->diffuse_color = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    program->shininess = 77.0f;
    program->options |= material_program_options;
    program->set_fade();
    auto* const unit = program->tex_unit(0);
    unit->set_tc_gen_base();
    unit->set_texture_handle(static_cast<std::int32_t>(material->add_extra_texture(decal_texture)));
    program->shader_core.assign("result.rgb = tex0; result.a = mul(tex0.a, color.a);");
    material->set_shader_program(program);
    if (mode == SlotDecalMode::mesh && !mesh.text.empty()) {
        engine::FilePath model_path;
        resolve_path(model_path, mesh, *base_directory);
        engine::SceneLoadOptions options;
        engine::IntrusivePointer<engine::Model> loaded;
        {
            engine::FilePath const directory;
            loaded = engine::load_scene_model(*job_state, model_path, directory, &options);
        }
        auto* const loaded_model = loaded.get();
        if (loaded_model != nullptr) {
            std::int32_t const optimize_flags = 0;
            loaded_model->optimize_meshes(&optimize_flags, nullptr);
            loaded_model->merge_meshes();
            if (loaded_model->has_meshes()) {
                auto const first_mesh = loaded_model->mesh_reference(0);
                if (first_mesh->as_standard_mesh() != nullptr) {
                    assign_material_to_entries(first_mesh.get(), material.get());
                }
                secondary = engine::IntrusivePointer<engine::MeshBase>::retained(first_mesh.get());
            }
            loaded_model->update_material_list();
            render_model = engine::IntrusivePointer<engine::Model>::retained(loaded_model);
        }
    } else {
        auto const half_width = width * 0.5f;
        auto const half_height = height * 0.5f;
        CreationMeshBuilderScope builder_scope;
        auto* const builder = &builder_scope.builder;
        auto* const created = new engine::Model();
        render_model.reset(created);
        builder->color = 0xffffff | ((alpha_byte(alpha) & 0xffU) << 24);
        builder->normal = {.x = 0.0f, .y = 0.0f, .z = 1.0f};
        builder->texture_coordinate = {.x = 0.5f - uv_scale.x, .y = uv_scale.y + 0.5f};
        builder->add_vertex({.x = -half_width, .y = half_height, .z = 0.0f});
        builder->texture_coordinate = {.x = 0.5f - uv_scale.x, .y = 0.5f - uv_scale.y};
        builder->add_vertex({.x = -half_width, .y = -half_height, .z = 0.0f});
        builder->texture_coordinate = {.x = uv_scale.x + 0.5f, .y = 0.5f - uv_scale.y};
        builder->add_vertex({.x = half_width, .y = -half_height, .z = 0.0f});
        builder->texture_coordinate = {.x = uv_scale.x + 0.5f, .y = uv_scale.y + 0.5f};
        builder->add_vertex({.x = half_width, .y = half_height, .z = 0.0f});
        builder->add_quad_of_last_vertices(material.get());
        created->add_mesh(builder->mesh.get());
        created->update_material_list();
        secondary = builder->mesh->create_secondary_mesh(false);
    }
    if (render_model.get() == nullptr) {
        return entity;
    }
    auto* const object = new FinalRenderDynamicSingleObject;
    entity = engine::IntrusivePointer<engine::Entity>(object);
    engine::ShaderFlag attach_flags{};
    object->element.attach_model(job_state, table, render_model.get(), &attach_flags, 0, false);
    if (secondary.get() != nullptr) {
        object->element.set_mesh_reference(secondary.get());
    }
    object->build_instanced_model_from_element(job_state);
    return entity;
}
}
