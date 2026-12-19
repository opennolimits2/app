#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/lightwave/envelope_lws3.hpp"
#include "engine/lightwave/imap_surface_block_lwo2.hpp"
#include "engine/lightwave/key_lws3.hpp"
#include "engine/lightwave/layer_lwo2.hpp"
#include "engine/lightwave/layer_object_lws3.hpp"
#include "engine/lightwave/lightwave_export.hpp"
#include "engine/lightwave/lightwave_object.hpp"
#include "engine/lightwave/lightwave_scene.hpp"
#include "engine/lightwave/node_lws3.hpp"
#include "engine/lightwave/null_object_lws3.hpp"
#include "engine/lightwave/object_lwo2.hpp"
#include "engine/lightwave/point_list_lwo2.hpp"
#include "engine/lightwave/surface_lwo2.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/node.hpp"
#include "engine/node_owner.hpp"
#include "engine/quaternion.hpp"
#include "engine/scalar_math.hpp"
#include "engine/standard_mesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::uint32_t double_sided_material_flag = 0x80;
constexpr std::uint32_t specular_override_mask = 0x3;

struct KeyElement {
    Vector3<float> value;
    double time = 0;
};

using MaterialSurfaces = std::map<Material*, lightwave::Surface_LWO2*>;
using NodeObjects = std::map<Node*, lightwave::Node_LWS3*>;

KeyElement rotation_element(Matrix4x3rm<float> const& matrix, double time) {
    auto const m1 = matrix.rows[0][1];
    auto const m2 = matrix.rows[0][2];
    auto const m4 = matrix.rows[1][0];
    auto const m5 = matrix.rows[1][1];
    auto const m6 = matrix.rows[1][2];
    auto const m9 = matrix.rows[2][1];
    auto const m10 = matrix.rows[2][2];
    auto const magnitude = std::fabs(m6);
    auto const negated = -m6;
    if (magnitude < 1.0f) {
        auto const pitch = ::asinf(negated);
        float heading = 0;
        float numerator = 0;
        float denominator = 0;
        if (::cosf(pitch) > 0.0f) {
            heading = ::atan2f(m2, m10);
            numerator = m4;
            denominator = m5;
        } else {
            heading = ::atan2f(-m2, -m10);
            numerator = -m4;
            denominator = -m5;
        }
        auto const bank = ::atan2f(numerator, denominator);
        return {.value = {-heading, -pitch, bank}, .time = time};
    }
    auto const first_square = m2 * m2;
    auto const second_square = m10 * m10;
    auto const length = std::sqrt(first_square + second_square);
    auto const pitch = ::atan2f(negated, length);
    float heading = 0;
    if (!(pitch < 0.0f)) {
        heading = ::atan2f(m1, m9);
    } else {
        heading = ::atan2f(-m1, -m9);
    }
    return {.value = {-heading, -pitch, 0.0f}, .time = time};
}

void add_envelope_channel(lightwave::Node_LWS3* node, std::int32_t channel, std::vector<KeyElement> const& elements, float Vector3<float>::*component) {
    auto envelope = std::make_unique<lightwave::Envelope_LWS3>(channel);
    envelope->allocate_keys(static_cast<std::int32_t>(elements.size()));
    for (std::size_t index = 0; index < elements.size(); ++index) {
        envelope->keys[index].time = elements[index].time;
        envelope->keys[index].value = static_cast<double>(elements[index].value.*component);
    }
    node->add_envelope(std::move(envelope));
}

void add_envelope_channels(lightwave::Node_LWS3* node, std::int32_t first_channel, std::vector<KeyElement> const& elements) {
    add_envelope_channel(node, first_channel, elements, &Vector3<float>::x);
    add_envelope_channel(node, first_channel + 1, elements, &Vector3<float>::y);
    add_envelope_channel(node, first_channel + 2, elements, &Vector3<float>::z);
}

std::vector<KeyElement> translation_elements(Node const* node, lightwave::Node_LWS3 const* parent_object) {
    std::vector<KeyElement> elements;
    auto const count = static_cast<std::int32_t>(node->translation_keys.size());
    if (count != 0) {
        elements.reserve(static_cast<std::size_t>(count));
    }
    for (std::int32_t index = 0; index < count; ++index) {
        auto const& key = node->translation_keys[index];
        elements.push_back({.value = key.value, .time = key.time});
    }
    if (count == 0) {
        elements.push_back({.value = {}, .time = 0});
    }
    Vector3<float> parent_pivot;
    if (parent_object != nullptr) {
        parent_pivot = parent_object->pivot;
    }
    for (auto& element : elements) {
        element.value.x = parent_pivot.x + element.value.x;
        element.value.y = parent_pivot.y + element.value.y;
        element.value.z = parent_pivot.z - element.value.z;
    }
    return elements;
}

std::vector<KeyElement> rotation_elements(Node const* node) {
    std::vector<KeyElement> elements;
    auto const count = static_cast<std::int32_t>(node->rotation_keys.size());
    if (count != 0) {
        elements.reserve(static_cast<std::size_t>(count));
    }
    Quaternion<float> accumulated;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const& key = node->rotation_keys[index];
        auto const current = key.key.rotation;
        if (index != 0) {
            accumulated = current.product(accumulated);
        } else {
            accumulated = current;
        }
        Matrix4x3rm<float> matrix;
        accumulated.to_matrix(matrix);
        elements.push_back(rotation_element(matrix, key.time));
    }
    if (count == 0) {
        elements.push_back({.value = {}, .time = 0});
    }
    return elements;
}

std::unique_ptr<lightwave::Surface_LWO2> create_material_surface(Model* model, Material* material, std::string const& name, FilePath const& directory,
                                                 LightWaveExportFlag flags, bool* placeholder_texture_used, lightwave::Object_LWO2* object) {
    auto surface = lightwave::Surface_LWO2::create(name);
    if ((material->flags & double_sided_material_flag) != 0) {
        surface->double_sided = true;
    }
    auto const color = material->color;
    surface->color.x = static_cast<float>(color & 0xffU) / 255.0f;
    surface->color.y = static_cast<float>((color >> 8) & 0xffU) / 255.0f;
    surface->color.z = static_cast<float>((color >> 16) & 0xffU) / 255.0f;
    float specular = 0.0f;
    if (((material->flags >> 16u) & specular_override_mask) == 0) {
        auto const specular_color = material->specular_color();
        auto const red = static_cast<float>(specular_color & 0xffU) / 255.0f;
        auto const green = static_cast<float>((specular_color >> 8) & 0xffU) / 255.0f;
        auto const blue = static_cast<float>((specular_color >> 16) & 0xffU) / 255.0f;
        auto const partial = red + green;
        auto const average = (blue + partial) / 3.0f;
        auto const limited = std::fmin(average, 1.0f);
        specular = average > 0.0f ? limited : 0.0f;
    }
    surface->specular = specular;
    surface->transparency = static_cast<float>((color >> 24) ^ 0xffU) / 255.0f;
    surface->smoothing_angle = radians(55.0f);
    FilePath texture_path;
    if (!material->texture.text.empty()) {
        texture_path.assign(material->texture);
    } else if (has_flag(flags, LightWaveExportFlag::placeholder_texture) && model->material_uses_texture_coordinates(material, 0)) {
        texture_path.assign_text("dummy.png");
        *placeholder_texture_used = true;
    }
    if (!texture_path.text.empty()) {
        if (texture_path.text[0] == '/' && (directory.text.empty() || !directory.relative_path_to(texture_path, texture_path, true))) {
            FilePath bare_name;
            bare_name.text = texture_path.file_name();
            texture_path.swap(bare_name);
        }
        std::string clip_name = texture_path.text;
        for (auto& character : clip_name) {
            if (character == '\\') {
                character = '/';
            }
        }
        auto const image = object->find_or_add_still_clip(clip_name, true);
        auto block = lightwave::IMAPSurfaceBlock_LWO2::create("\x7f", true, lightwave::OpacityType_LWO2::normal, image, lightwave::ImageProjection_LWO2::uv, lightwave::ProjectionAxis_LWO2::x, {}, {1.0f, 1.0f, 1.0f}, {},
                                                              "UV Map", 1.0f, 1.0f, 1.0f);
        surface->color_blocks.push_back(std::move(block));
    }
    if (has_flag(flags, LightWaveExportFlag::vertex_colors)) {
        surface->set_vertex_color(true, "RGBA Map", 1.0f);
    }
    return surface;
}

void export_scene_nodes(Model* model, FilePath const& relative_path, LightwaveScene* scene, std::vector<Node*> const& nodes, NodeObjects& node_objects) {
    for (auto* const node : nodes) {
        lightwave::Node_LWS3* created = nullptr;
        auto has_layer = false;
        auto* const owner = node->owner.get();
        if (owner != nullptr && owner->mesh != nullptr) {
            auto const layer_index = model->mesh_index(owner->mesh.get());
            if (layer_index != -1) {
                std::string name;
                relative_path.get_text(name);
                created = scene->add_object(std::make_unique<lightwave::LayerObject_LWS3>(layer_index + 1, name));
                has_layer = true;
            }
        }
        auto const has_light = node->light != nullptr;
        if (has_light) {
            auto* const light = scene->add_light(std::make_unique<lightwave::Light_LWS3>());
            light->name = node->name;
            created = light;
        }
        if (node->camera_transform != nullptr) {
            auto* const camera = scene->add_camera(std::make_unique<lightwave::Camera_LWS3>());
            camera->name = node->name;
            created = camera;
        } else if (has_light || has_layer) {
            if (created == nullptr) {
                continue;
            }
        } else {
            created = scene->add_object(std::make_unique<lightwave::NullObject_LWS3>(node->name));
        }
        node_objects.try_emplace(node, created);
    }
}
}

LightwaveExport export_lightwave_model(Model* model, FilePath const& directory, FilePath const& path, LightWaveExportFlag flags, bool* placeholder_texture_used) {
    FilePath relative_path;
    directory.relative_path_to(path, relative_path, true);
    LightwaveExport owned;
    owned.object = std::make_unique<lightwave::Object_LWO2>();
    owned.scene = std::make_unique<LightwaveScene>();
    auto* const object = owned.object.get();
    auto* const scene = owned.scene.get();
    float frame_rate = 0;
    if (model->frame_rate == 0) {
        double detected = 0;
        auto const known = model->estimate_frame_rate(&detected);
        auto const converted = static_cast<float>(detected);
        frame_rate = known != false ? converted : 30.0f;
    } else {
        frame_rate = static_cast<float>(model->frame_rate);
    }
    if (frame_rate > 0) {
        scene->frames_per_second = frame_rate;
    }
    MaterialSurfaces material_surfaces;
    std::string name;
    auto const material_count = static_cast<std::int32_t>(model->material_count());
    for (std::int32_t index = 0; index < material_count; ++index) {
        auto* const material = model->material_at(index);
        name = material->name;
        if (name.empty() && material_count == 1) {
            name.assign("default");
        }
        auto* const surface =
            object->surfaces.emplace_back(create_material_surface(model, material, name, directory, flags, placeholder_texture_used, object)).get();
        material_surfaces.try_emplace(material, surface);
    }
    auto const mesh_count = static_cast<std::int32_t>(model->mesh_count());
    for (std::int32_t index = 0; index < mesh_count; ++index) {
        auto const mesh_reference = model->mesh_reference(index);
        auto* const mesh = mesh_reference.get();
        auto* const layer = object->layer(static_cast<std::uint16_t>(index));
        layer->set_name(mesh->name);
        auto* const points = layer->add_point_list();
        object->export_mesh_vertices(points, mesh, flags);
        layer->export_mesh_faces(points, mesh, material_surfaces);
    }
    std::vector<Node*> nodes;
    auto const node_count = static_cast<std::int32_t>(model->node_count());
    for (std::int32_t index = 0; index < node_count; ++index) {
        auto* const node = model->node_at(index);
        if (node != nullptr) {
            nodes.push_back(node);
        }
    }
    NodeObjects node_objects;
    export_scene_nodes(model, relative_path, scene, nodes, node_objects);
    for (auto const& entry : node_objects) {
        auto* const parent = entry.first->parent.get();
        if (parent == nullptr || node_objects.empty()) {
            continue;
        }
        auto const found = node_objects.find(const_cast<Node*>(parent));
        if (found != node_objects.end()) {
            entry.second->parent = found->second;
        }
    }
    for (auto const& entry : node_objects) {
        auto const& pivot = entry.first->pivot;
        if (pivot.x != 0 || pivot.y != 0 || pivot.z != 0) {
            entry.second->pivot = {pivot.x, pivot.y, -pivot.z};
        }
    }
    for (auto const& entry : node_objects) {
        auto* const node = entry.first;
        auto* const node_object = entry.second;
        auto const positions = translation_elements(node, node_object->parent);
        auto const rotations = rotation_elements(node);
        std::vector<KeyElement> scales;
        auto const scale_count = static_cast<std::int32_t>(node->scale_keys.size());
        if (scale_count != 0) {
            scales.reserve(static_cast<std::size_t>(scale_count));
        }
        for (std::int32_t index = 0; index < scale_count; ++index) {
            auto const& key = node->scale_keys[index];
            scales.push_back({.value = key.value, .time = key.time});
        }
        if (scale_count == 0) {
            scales.push_back({.value = {1.0f, 1.0f, 1.0f}, .time = 0});
        }
        add_envelope_channels(node_object, 0, positions);
        add_envelope_channels(node_object, 3, rotations);
        add_envelope_channels(node_object, 6, scales);
    }
    return owned;
}
}
