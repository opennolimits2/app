#include "engine/collada/collada_conversion.hpp"

#include "engine/allege.hpp"
#include "engine/collada/animation_conversion.hpp"
#include "engine/collada/converted_geometry.hpp"
#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/light.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/nlvm/nlvm_native_math3d.hpp"
#include "engine/node.hpp"
#include "engine/node_cache.hpp"
#include "engine/node_owner.hpp"
#include "engine/node_runtime_cache_node.hpp"
#include "engine/quaternion.hpp"
#include "engine/string_tools.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine::collada {
Model* create_conversion_model(FilePath const& directory) {
    auto* const model = new Model();
    model->source_path.assign(directory);
    return model;
}

ConversionState::ConversionState(Model* target, ColladaDocument const* source, SceneLoadOptions const* load_options)
    : model(target), document(source), options(load_options) {}

void ConversionState::read_asset() {
    auto const* const asset = document->asset.get();
    fbx_exporter = 0;
    if (asset == nullptr) {
        return;
    }
    if (asset->unit != nullptr) {
        auto const meters = asset->unit->meters;
        if (meters > 0x1p-22 && meters != 1.0) {
            unit_meters = meters;
        }
    }
    if (asset->up_axis != nullptr) {
        auto const axis = *asset->up_axis;
        if (axis <= UpAxis::z_up) {
            up_axis = axis;
        }
    }
    if (asset->authoring_tool == nullptr) {
        return;
    }
    auto const* const tool = asset->authoring_tool->c_str();
    static_cast<void>(starts_with(tool, "Blender"));
    fbx_exporter = starts_with(tool, "FBX COLLADA exporter");
}

void ConversionState::convert_animation_time_lines() {
    for (auto& [source, entry] : context.instances) {
        if (entry.nodes.empty() || entry.channels.empty()) {
            continue;
        }
        for (auto const& target : entry.nodes) {
            if (entry.channels.empty()) {
                continue;
            }
            entry.convert_target(source, target.get());
        }
    }
    context = {};
}

void ConversionState::bind_helper_nodes() {
    model->rebuild_mesh_list();
    if (joints.empty()) {
        return;
    }
    auto const mesh_count = static_cast<std::int32_t>(model->mesh_count());
    auto announced = false;
    auto all_found = true;
    for (std::int32_t mesh_index = 0; mesh_index < mesh_count; ++mesh_index) {
        auto* const mesh = model->mesh_at(mesh_index);
        auto const part_count = mesh->part_count;
        for (std::int32_t part_index = 0; part_index < part_count; ++part_index) {
            if (!announced) {
                log_verbose("Binding helper nodes to bones...\n");
            }
            announced = true;
            auto& part = mesh->parts[part_index];
            if (part.name.empty()) {
                continue;
            }
            auto const found = joints.find(part.name);
            if (found == joints.end() || found->second == nullptr) {
                log_verbose("No helper node found for bone %s\n", part.name.c_str());
                all_found = false;
                continue;
            }
            part.bone_node = found->second.get();
        }
    }
    if (all_found && announced) {
        log_verbose("Success\n");
    }
}

namespace {
void scale_vector_keys(std::vector<VectorKeyFrame>& keys, float scale) {
    for (auto& key : keys) {
        auto& value = key.value;
        value = {.x = value.x * scale, .y = value.y * scale, .z = value.z * scale};
    }
}

void scale_translation_keys(engine::Node* node, float scale) {
    if (static_cast<std::int32_t>(node->translation_keys.size()) < 1) {
        return;
    }
    scale_vector_keys(node->translation_keys, scale);
    node->flags |= NodeFlag::translation_keys_invalid;
}

void scale_root_keys(engine::Node* node, float scale) {
    auto const scale_count = static_cast<std::int32_t>(node->scale_keys.size());
    if (scale_count == 0) {
        node->resize_scale_keys(1, false);
        node->flags |= NodeFlag::scale_keys_invalid;
        auto& key = node->scale_keys[0];
        key.time = 0.0;
        key.value = {.x = scale, .y = scale, .z = scale};
    } else if (scale_count >= 1) {
        scale_vector_keys(node->scale_keys, scale);
        node->flags |= NodeFlag::scale_keys_invalid;
    }
    scale_translation_keys(node, scale);
}

Matrix4x4<float> up_axis_matrix(UpAxis up_axis) {
    if (up_axis == UpAxis::z_up) {
        return {{{
            {.x = 1, .y = 0, .z = 0, .w = 0},
            {.x = 0, .y = 0, .z = -1, .w = 0},
            {.x = 0, .y = 1, .z = 0, .w = 0},
            {.x = 0, .y = 0, .z = 0, .w = 1},
        }}};
    }
    return {{{
        {.x = 0, .y = 1, .z = 0, .w = 0},
        {.x = -1, .y = 0, .z = 0, .w = 0},
        {.x = 0, .y = 0, .z = 1, .w = 0},
        {.x = 0, .y = 0, .z = 0, .w = 1},
    }}};
}

void rotate_up_axis(engine::Node* node, UpAxis up_axis) {
    auto const matrix = up_axis_matrix(up_axis);
    Quaternion<float> correction;
    correction.set_from_matrix4x4(matrix);
    if (static_cast<std::int32_t>(node->rotation_keys.size()) != 0) {
        auto& key = node->rotation_keys[0].key;
        auto const combined = correction.product(key.rotation);
        node->flags |= NodeFlag::rotation_keys_invalid;
        key.set_from_rotation(combined);
    } else {
        node->resize_rotation_keys(1, false);
        node->flags |= NodeFlag::rotation_keys_invalid;
        node->rotation_keys[0].key.set_from_rotation(correction);
    }
    auto const count = static_cast<std::int32_t>(node->translation_keys.size());
    for (std::int32_t index = 0; index < count; ++index) {
        node->flags |= NodeFlag::translation_keys_invalid;
        auto& value = node->translation_keys[index].value;
        Vector3<float> rotated;
        transform_point_matrix4x4_dispatched(matrix, value, rotated);
        value = rotated;
    }
}

Vector3<float> normalized_or_zero(Vector3<float> const& vector) {
    auto const length = std::sqrt(vector.z * vector.z + (vector.x * vector.x + vector.y * vector.y));
    if (length < 0x1p-22f) {
        return {.x = 0, .y = 0, .z = 0};
    }
    auto const inverse = 1.0f / length;
    return {.x = vector.x * inverse, .y = vector.y * inverse, .z = vector.z * inverse};
}

Vector3<float> world_translation(Matrix4x3rm<float> const& world) {
    return {.x = world.rows[0][3], .y = world.rows[1][3], .z = world.rows[2][3]};
}

engine::Node* find_target_node(Model* model, std::string const& name) {
    for (auto const& candidate : model->nodes) {
        if (candidate->owner != nullptr || candidate->light != nullptr || candidate->camera_transform != nullptr) {
            continue;
        }
        if (candidate->name == name) {
            return candidate.get();
        }
    }
    return nullptr;
}

void look_at_target(Model* model, NodeCache& cache, std::string const& name, Matrix4x3rm<float>& world) {
    auto* const target = find_target_node(model, name);
    if (target == nullptr) {
        return;
    }
    auto const acquired = cache.acquire(target);
    acquired->update(0.0);
    auto const position = world_translation(acquired->world);
    world.set_look_at(world.rows[0][3], world.rows[1][3], world.rows[2][3], position.x, position.y, position.z, world.rows[0][1],
                      world.rows[1][1], world.rows[2][1]);
    auto const look_at = world;
    look_at.invert_affine_into(world);
}

void update_camera(Model* model, engine::Node* node, bool look_at_targets) {
    NodeCache cache;
    auto const acquired = cache.acquire(node);
    acquired->update(0.0);
    auto world = acquired->world;
    world.normalize_axes();
    if (look_at_targets && !node->name.empty()) {
        std::string target_name = node->name;
        target_name.append("_Target");
        look_at_target(model, cache, target_name, world);
    }
    *node->camera_transform = world;
}

void update_light(engine::Node* node) {
    NodeCache cache;
    auto* const light = node->light.get();
    if (light == nullptr) {
        return;
    }
    auto const acquired = cache.acquire(node);
    acquired->update(0.0);
    auto const world = acquired->world;
    if (light->type == engine::LightType::point) {
        auto const position = world_translation(world);
        light->set_point(position, light->range);
        return;
    }
    if (light->type != engine::LightType::spot) {
        return;
    }
    auto const direction = normalized_or_zero(world.rotate_vector({.x = 0, .y = 0, .z = -1}));
    auto const up = normalized_or_zero(world.rotate_vector({.x = 0, .y = 1, .z = 0}));
    auto const position = world_translation(world);
    light->set_spot(position, light->cone_angle, light->spot_exponent, light->range, direction, up);
}
}

void ConversionState::apply_unit_and_up_axis() {
    auto const skinned = options->skinned_model;
    auto const scales_roots = unit_meters != 1.0 && skinned;
    auto const scale = static_cast<float>(unit_meters);
    for (auto const& node : model->nodes) {
        if (!skinned) {
            scale_translation_keys(node.get(), scale);
            node->set_pivot({.x = node->pivot.x * scale, .y = node->pivot.y * scale, .z = node->pivot.z * scale});
        }
        if (node->parent != nullptr) {
            continue;
        }
        if (scales_roots) {
            scale_root_keys(node.get(), scale);
        }
        if (up_axis == UpAxis::y_up) {
            continue;
        }
        rotate_up_axis(node.get(), up_axis);
    }
}

void ConversionState::update_cameras_and_lights() {
    model->mark_skinned_mesh_nodes();
    model->build_key_caches();
    auto const look_at_targets = (fbx_exporter & (options->target_nodes_to_look_at ? 1u : 0u)) != 0;
    for (auto const& node : model->nodes) {
        if (node->camera_transform == nullptr) {
            continue;
        }
        update_camera(model, node.get(), look_at_targets);
    }
    for (auto const& node : model->nodes) {
        update_light(node.get());
    }
    if (options->head_nodes_to_cameras) {
        model->convert_head_nodes_to_cameras(false);
    }
    model->build_key_caches();
    model->update_material_list();
}

void ConversionState::decode_inputs(std::vector<std::unique_ptr<Input>> const& inputs, Mesh const* mesh) {
    tables.decode_vertex_inputs(inputs.data(), inputs.data() + inputs.size(), mesh);
}

std::int32_t ConversionState::add_composed_vertex(IndexLayout const& layout, std::uint32_t const* indices, std::uint64_t indices_size) {
    Vertex vertex;
    auto const position_index = layout.compose_vertex(vertex, indices, indices_size, tables);
    return static_cast<std::int32_t>(accumulator.unique.add_vertex(vertex, position_index));
}

void ConversionState::accumulate_triangles(Mesh const* mesh) {
    for (auto const* triangles = mesh->triangles.get(); triangles != nullptr; triangles = triangles->next.get()) {
        decode_inputs(triangles->inputs, mesh);
        auto const material = accumulator.material_for_symbol(triangles->material);
        auto const layout = IndexLayout(&triangles->inputs);
        std::uint64_t const stride = layout.stride;
        if (stride == 0) {
            continue;
        }
        auto const count = triangles->count;
        if (count == 0) {
            continue;
        }
        auto const& indices = triangles->indices;
        auto const available = indices.size() / stride;
        auto const needed = static_cast<std::uint32_t>(count * 3);
        if (available < needed) {
            continue;
        }
        auto const advance = static_cast<std::uint32_t>(layout.stride * 3);
        auto const* cursor = indices.data();
        for (std::uint64_t triangle = 0; triangle != count; ++triangle) {
            auto& entry = accumulator.append_default_entry();
            entry.material = material;
            entry.vertices[0] = add_composed_vertex(layout, cursor, stride);
            auto const* const second = cursor + stride;
            entry.vertices[1] = add_composed_vertex(layout, second, stride);
            auto const* const third = second + stride;
            entry.vertices[2] = add_composed_vertex(layout, third, stride);
            cursor += advance;
        }
    }
}

void ConversionState::accumulate_polylists(Mesh const* mesh) {
    for (auto const& polylist : mesh->polylists) {
        decode_inputs(polylist->inputs, mesh);
        auto const material = accumulator.material_for_symbol(polylist->material);
        auto const layout = IndexLayout(&polylist->inputs);
        auto const& indices = polylist->indices;
        auto const& vertex_counts = polylist->vertex_counts;
        if (indices.empty() || vertex_counts.empty()) {
            continue;
        }
        std::uint64_t offset = 0;
        for (auto const vertex_count : vertex_counts) {
            auto const consumed = static_cast<std::uint32_t>(layout.stride * vertex_count);
            auto const next_offset = offset + consumed;
            if (vertex_count == 0 || next_offset > indices.size()) {
                break;
            }
            layout.convert_primitive_indices(vertex_count, indices.data() + offset, consumed, tables, material.get(),
                                             accumulator);
            offset = next_offset;
        }
    }
}

void ConversionState::accumulate_polygons(Mesh const* mesh) {
    for (auto const& polygon : mesh->polygons) {
        decode_inputs(polygon->inputs, mesh);
        auto const material = accumulator.material_for_symbol(polygon->material);
        auto const layout = IndexLayout(&polygon->inputs);
        std::uint64_t const stride = layout.stride;
        if (stride == 0) {
            continue;
        }
        auto const& lists = polygon->index_lists;
        ASSERT(lists.size() < UINT32_MAX);
        auto const list_count = std::min<std::uint32_t>(polygon->count, static_cast<std::uint32_t>(lists.size()));
        for (std::uint32_t list_index = 0; list_index != list_count; ++list_index) {
            auto const& list = *lists[list_index];
            auto const vertex_count = list.size() / stride;
            ASSERT(vertex_count < UINT32_MAX);
            if (static_cast<std::uint32_t>(vertex_count) == 0) {
                continue;
            }
            layout.convert_primitive_indices(static_cast<std::uint32_t>(vertex_count), list.data(), list.size(), tables,
                                             material.get(), accumulator);
        }
    }
}

void ConversionState::accumulate_fans(Mesh const* mesh) {
    for (auto const& fan : mesh->triangle_fans) {
        decode_inputs(fan->inputs, mesh);
        auto const material = accumulator.material_for_symbol(fan->material);
        auto const layout = IndexLayout(&fan->inputs);
        std::uint64_t const stride = layout.stride;
        if (stride == 0) {
            continue;
        }
        auto const& lists = fan->index_lists;
        ASSERT(lists.size() < UINT32_MAX);
        auto const list_count = std::min<std::uint32_t>(fan->count, static_cast<std::uint32_t>(lists.size()));
        for (std::uint32_t list_index = 0; list_index != list_count; ++list_index) {
            auto const& list = *lists[list_index];
            auto const quotient = list.size() / stride;
            ASSERT(quotient < UINT32_MAX);
            auto const vertex_count = static_cast<std::uint32_t>(quotient);
            if (vertex_count == 0) {
                continue;
            }
            auto const needed = static_cast<std::uint32_t>(layout.stride * vertex_count);
            if (vertex_count < 3 || list.size() < needed) {
                continue;
            }
            auto const* cursor = list.data();
            auto const center = add_composed_vertex(layout, cursor, stride);
            cursor += stride;
            auto previous = add_composed_vertex(layout, cursor, stride);
            for (std::uint32_t corner = 2; corner != vertex_count; ++corner) {
                cursor += stride;
                auto const current = add_composed_vertex(layout, cursor, stride);
                auto& entry = accumulator.append_default_entry();
                entry.vertices = {center, previous, current};
                entry.material = material;
                previous = current;
            }
        }
    }
}

void ConversionState::accumulate_strips(Mesh const* mesh) {
    for (auto const& strip : mesh->triangle_strips) {
        decode_inputs(strip->inputs, mesh);
        auto const material = accumulator.material_for_symbol(strip->material);
        auto const layout = IndexLayout(&strip->inputs);
        std::uint64_t const stride = layout.stride;
        if (stride == 0) {
            continue;
        }
        auto const& lists = strip->index_lists;
        ASSERT(lists.size() < UINT32_MAX);
        auto const list_count = std::min<std::uint32_t>(strip->count, static_cast<std::uint32_t>(lists.size()));
        for (std::uint32_t list_index = 0; list_index != list_count; ++list_index) {
            auto const& list = *lists[list_index];
            auto const quotient = list.size() / stride;
            ASSERT(quotient < UINT32_MAX);
            auto const vertex_count = static_cast<std::uint32_t>(quotient);
            if (vertex_count == 0) {
                continue;
            }
            auto const needed = static_cast<std::uint32_t>(layout.stride * vertex_count);
            if (vertex_count < 3 || list.size() < needed) {
                continue;
            }
            auto const* cursor = list.data();
            auto first = add_composed_vertex(layout, cursor, stride);
            cursor += stride;
            auto second = add_composed_vertex(layout, cursor, stride);
            for (std::uint32_t corner = 2; corner != vertex_count; ++corner) {
                cursor += stride;
                auto const third = add_composed_vertex(layout, cursor, stride);
                auto& entry = accumulator.append_default_entry();
                entry.vertices = {first, second, third};
                entry.material = material;
                if ((corner & 1) == 0) {
                    first = third;
                } else {
                    second = third;
                }
            }
        }
    }
}

void ConversionState::fill_mesh(StandardMesh* mesh) {
    auto& unique = accumulator.unique;
    ASSERT(unique.vertices.size() < INT32_MAX);
    auto const vertex_count = static_cast<std::int32_t>(unique.vertices.size());
    mesh->resize_vertices(vertex_count, false);
    if (vertex_count != 0) {
        auto const scale = static_cast<float>(unit_meters);
        for (std::int32_t index = 0; index != vertex_count; ++index) {
            Vertex vertex = unique.vertices[static_cast<std::size_t>(index)];
            if (!options->skinned_model) {
                vertex.position.x = vertex.position.x * scale;
                vertex.position.y = vertex.position.y * scale;
                vertex.position.z = vertex.position.z * scale;
            }
            mesh->set_vertex(index, vertex);
        }
    }
    auto const& entries = accumulator.entries;
    ASSERT(entries.size() < INT32_MAX);
    auto const entry_count = static_cast<std::int32_t>(entries.size());
    mesh->resize_node_entries(entry_count, false);
    for (std::int32_t index = 0; index != entry_count; ++index) {
        mesh->set_node_entry(index, entries[static_cast<std::size_t>(index)]);
    }
}

void ConversionState::convert_geometry(Geometry const& geometry, Mesh const* mesh) {
    accumulator.unique.indices.clear();
    accumulator.unique.vertices.clear();
    accumulator.unique.position_indices.clear();
    accumulator.entries.clear();
    accumulator.materials.clear();
    auto* const record = new ConvertedGeometry();
    IntrusivePointer<RefObject> owned_record(record);
    auto const skinned = options->skinned_model;
    accumulate_triangles(mesh);
    accumulate_polylists(mesh);
    accumulate_polygons(mesh);
    accumulate_fans(mesh);
    accumulate_strips(mesh);
    accumulator.repair_zero_normals();
    record->mesh.reset(new StandardMesh());
    record->mesh->set_name(geometry.name);
    if (skinned) {
        auto const& position_indices = accumulator.unique.position_indices;
        auto& sets = record->vertex_sets;
        ASSERT(sets.empty());
        sets.clear();
        ASSERT(position_indices.size() < UINT32_MAX);
        for (std::uint32_t index = 0; index != position_indices.size(); ++index) {
            auto& members = sets[position_indices[index]];
            if (std::find(members.begin(), members.end(), index) == members.end()) {
                members.push_back(index);
            }
        }
    }
    fill_mesh(record->mesh.get());
    geometries.try_emplace(geometry.id, std::move(owned_record));
}

namespace {
constexpr std::uint32_t texture_flag = 0x4;

constexpr std::int32_t POWER_LIMIT = 0x80;

constexpr char EFFECT_PREFIX = '#';
}

Image const* ConversionState::find_image_through_effect(Effect const* effect, char const* texture_name) {
    NewParam const* sampler_param = nullptr;
    for (auto const& param : effect->new_params) {
        if (param->sid == texture_name) {
            sampler_param = param.get();
            break;
        }
    }
    if (sampler_param == nullptr) {
        return nullptr;
    }
    auto const* const sampler = sampler_param->sampler.get();
    if (sampler == nullptr) {
        return nullptr;
    }
    auto const& images = document->images;
    if (sampler->source.empty()) {
        auto const& url = sampler->image_url;
        if (url.empty() || url[0] != EFFECT_PREFIX || images.empty()) {
            return nullptr;
        }
        return document->find_image(url.c_str() + 1);
    }
    for (auto const& param : effect->new_params) {
        if (param->sid != sampler->source) {
            continue;
        }
        auto const* const surface = param->surface.get();
        if (surface == nullptr || surface->type != "2D" || surface->init_from.empty()) {
            continue;
        }
        if (images.empty()) {
            return nullptr;
        }
        return document->find_image(surface->init_from.c_str());
    }
    return nullptr;
}

void ConversionState::apply_texture(Effect const* effect, Shading const* shading, engine::Material* material) {
    auto const& texture_name = shading->diffuse.texture->texture;
    FilePath path;
    log_model_loader_message(&loader, "Need Texture: %s", texture_name.c_str());
    path.clear();
    auto const* image = document->find_image(texture_name.c_str());
    if (image == nullptr) {
        image = find_image_through_effect(effect, texture_name.c_str());
    }
    if (image != nullptr) {
        log_model_loader_message(&loader, "Found: %s", image->init_from.c_str());
        if (!image->init_from.empty() && resolve_image_location(image->init_from, path, true, &loader)) {
            material->set_texture(path);
            material->flags |= texture_flag;
        }
    }
    material->color = 0xffffffff;
}

void ConversionState::apply_shading(Effect const* effect, Shading const* shading, engine::Material* material) {
    PackedColor specular;
    specular.channels = 0xff000000;
    if (shading->diffuse.texture != nullptr) {
        apply_texture(effect, shading, material);
    } else if (auto const* const color = shading->diffuse.color.get(); color != nullptr) {
        PackedColor diffuse;
        diffuse.set_red_fraction((*color)[0]);
        diffuse.set_green_fraction((*color)[1]);
        diffuse.set_blue_fraction((*color)[2]);
        diffuse.set_alpha(0xff);
        diffuse.set_alpha(0xff);
        material->color = diffuse.channels;
    }
    auto const* const specular_color = shading->specular.color.get();
    if (specular_color != nullptr) {
        specular.set_red_fraction((*specular_color)[0]);
        specular.set_green_fraction((*specular_color)[1]);
        specular.set_blue_fraction((*specular_color)[2]);
        specular.set_alpha(0xff);
        specular.set_alpha(0xff);
    }
    std::uint32_t specular_power = 0x50;
    if (shading->has_shininess) {
        auto const shininess = shading->shininess;
        auto scaled = std::fmin(shininess, 1.0) * 128.0;
        scaled = shininess > 0.0 ? scaled : 0.0;
        auto const rounding = scaled < 0.0 ? -0.49999999999999989 : 0.5;
        auto power = static_cast<std::int32_t>(scaled + rounding);
        power = power < POWER_LIMIT ? power : POWER_LIMIT;
        power = power > 0 ? power : 0;
        specular_power = static_cast<std::uint32_t>(power) & 0xff;
    }
    material->set_specular(specular.channels, specular_power);
}

void ConversionState::convert_material(collada::Material const& source) {
    auto const& url = source.effect_url;
    if (url.empty() || url[0] != EFFECT_PREFIX) {
        return;
    }
    Effect const* effect = nullptr;
    for (auto const& candidate : document->effect_library.effects) {
        if (candidate->id == url.c_str() + 1) {
            effect = candidate.get();
            break;
        }
    }
    if (effect == nullptr) {
        if (catalog.default_material.get() == nullptr) {
            {
                auto default_material = engine::Material::create();
                std::swap(catalog.default_material, default_material);
            }
            catalog.default_material->reset();
        }
        auto pending = IntrusivePointer<RefObject>::retained(catalog.default_material.get());
        auto const [position, inserted] = catalog.materials.try_emplace(source.id);
        if (inserted) {
            position->second = std::move(pending);
        }
        return;
    }
    auto created = engine::Material::create();
    created->reset();
    created->set_specular(0xff000000, 0x4d);
    created->color = 0xff000000;
    Shading const* shading = effect->lambert.get();
    if (shading == nullptr) {
        shading = effect->phong.get();
    }
    if (shading == nullptr) {
        shading = effect->blinn.get();
    }
    if (shading != nullptr) {
        apply_shading(effect, shading, created.get());
    }
    created->set_name(source.name);
    auto const [position, inserted] = catalog.materials.try_emplace(source.id);
    if (!inserted) {
        return;
    }
    position->second = IntrusivePointer<RefObject>::retained(created.get());
}

void ConversionState::convert_materials() {
    for (auto const& source : document->material_library.materials) {
        convert_material(*source);
    }
}

void ConversionState::convert_scene_nodes() {
    auto const* const scene = document->scene.get();
    if (scene == nullptr) {
        return;
    }
    auto const& url = scene->url;
    if (url.empty() || url[0] != '#') {
        return;
    }
    auto const* const visual_scene = document->visual_scene_library.find_visual_scene(url.c_str() + 1);
    if (visual_scene == nullptr) {
        return;
    }
    auto* const joint_map = !options->skinned_model ? nullptr : &joints;
    for (auto const& node : visual_scene->nodes) {
        context.convert_node(document, node.get(), nullptr, model, &geometries, &catalog, joint_map);
    }
    for (auto const& animation : document->animation_library.animations) {
        animation->convert(&context.instances);
    }
}
}
