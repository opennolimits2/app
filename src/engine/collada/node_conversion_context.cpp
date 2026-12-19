#include "engine/collada/node_conversion_context.hpp"

#include "engine/allege.hpp"
#include "engine/collada/converted_geometry.hpp"
#include "engine/collada/material_bindings.hpp"
#include "engine/collada/material_catalog.hpp"
#include "engine/collada/scene_conversion.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/light.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/model.hpp"
#include "engine/nlvm/nlvm_native_math3d.hpp"
#include "engine/node.hpp"
#include "engine/node_owner.hpp"
#include "engine/program_environment.hpp"
#include "engine/scalar_math.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine::collada {
RefObject* NodeConversionContext::find_geometry(std::map<std::string, IntrusivePointer<RefObject>> const& geometries, std::string const& url) {
    if (url.empty() || url[0] != '#' || geometries.empty()) {
        return nullptr;
    }
    auto const found = geometries.find(std::string(url.c_str() + 1));
    if (found == geometries.end()) {
        return nullptr;
    }
    return found->second.get();
}

void NodeConversionContext::attach_mesh(engine::Node* node, IntrusivePointer<StandardMesh> const& mesh) {
    if (mesh.get() == nullptr) {
        return;
    }
    if (node->owner == nullptr) {
        auto owner = create_node_owner();
        node->set_owner(owner);
    }
    node->owner->set_mesh(mesh.get());
}

void NodeConversionContext::convert_instance_geometries(engine::Node* node, Node const* source, std::vector<std::unique_ptr<InstanceGeometry>> const* instances,
                                                        std::map<std::string, IntrusivePointer<RefObject>> const* geometries, MaterialCatalog* catalog) {
    std::vector<MaterialBindings> bindings;
    bindings.reserve(instances->size());
    for (auto const& instance : *instances) {
        auto* const geometry = find_geometry(*geometries, instance->url);
        if (geometry == nullptr) {
            continue;
        }
        bindings.emplace_back(geometry, instance->bind_material.get(), nullptr);
    }
    if (bindings.empty()) {
        return;
    }
    auto const mesh = build_instance_mesh(&bindings, source->name.c_str(), catalog, false);
    attach_mesh(node, mesh);
}

namespace {
constexpr std::size_t UNSET_INDEX = ~std::size_t{0};

constexpr float MINIMUM_VECTOR_LENGTH = 0x1p-22f;

struct ObjectOrder {
    using is_transparent = void;

    static RefObject* key(RefObject* object) {
        return object;
    }

    static RefObject* key(IntrusivePointer<RefObject> const& reference) {
        return reference.get();
    }

    template <typename Left, typename Right>
    bool operator()(Left const& left, Right const& right) const {
        return key(left) < key(right);
    }
};

using MaterialRemap = std::map<IntrusivePointer<RefObject>, IntrusivePointer<RefObject>, ObjectOrder>;

void apply_bind_shape(StandardMesh* mesh, Matrix4x4<float> const& bind_shape, std::uint32_t vertex_total) {
    for (std::uint32_t index = 0; index != vertex_total; ++index) {
        auto& vertex = mesh->vertices[index];
        Vector3<float> transformed;
        transform_point_matrix4x4_dispatched(bind_shape, vertex.position, transformed);
        vertex.position = transformed;
        Vector3<float> rotated;
        rotate_vector_matrix4x4_dispatched(bind_shape, vertex.normal, rotated);
        vertex.normal.x = rotated.x;
        auto const length = std::sqrt(rotated.x * rotated.x + rotated.y * rotated.y + rotated.z * rotated.z);
        if (!(length < MINIMUM_VECTOR_LENGTH)) {
            auto const reciprocal = 1.0f / length;
            vertex.normal.x = rotated.x * reciprocal;
            vertex.normal.y = rotated.y * reciprocal;
            vertex.normal.z = rotated.z * reciprocal;
        } else {
            vertex.normal.x = 0.0f;
            vertex.normal.y = 0.0f;
            vertex.normal.z = 0.0f;
        }
    }
}

void decode_skinning(StandardMesh* mesh, ConvertedGeometry const* geometry, ControllerSkin const* skin, VertexWeights const* weights) {
    std::vector<std::string> joint_names;
    std::vector<Matrix4x4<float>> inverse_binds;
    Matrix4x4<float> bind_shape;
    if (skin->bind_shape_matrix != nullptr) {
        convert_matrix4x4<float, double>(matrix4x4_from_column_major(skin->bind_shape_matrix->data()), bind_shape);
    } else {
        bind_shape.columns = {Vector4<float>{.x = 1.0f}, Vector4<float>{.y = 1.0f}, Vector4<float>{.z = 1.0f}, Vector4<float>{.w = 1.0f}};
    }
    auto const* const joints = skin->joints.get();
    if (joints == nullptr || joints->empty()) {
        return;
    }
    auto const* const sources_begin = skin->sources.data();
    auto const* const sources_end = sources_begin + skin->sources.size();
    Source* joint_source = nullptr;
    Source* inverse_source = nullptr;
    for (auto const& input : *joints) {
        if (input->semantic == "JOINT") {
            if (input->source[0] == '#') {
                if (auto* const found = find_source(sources_begin, sources_end, input->source.c_str() + 1)) {
                    joint_source = found;
                }
            }
        } else if (input->semantic == "INV_BIND_MATRIX") {
            if (input->source[0] == '#') {
                if (auto* const found = find_source(sources_begin, sources_end, input->source.c_str() + 1)) {
                    inverse_source = found;
                }
            }
        }
    }
    if (joint_source != nullptr && inverse_source != nullptr) {
        joint_source->decode_joint_names(joint_names);
        inverse_source->decode_inverse_bind_matrices(inverse_binds);
    }
    if (joint_source == nullptr) {
        return;
    }
    if (joint_names.size() != inverse_binds.size()) {
        return;
    }
    auto const& weight_inputs = weights->inputs;
    if (weight_inputs.empty()) {
        return;
    }
    std::size_t joint_input = UNSET_INDEX;
    std::size_t weight_input = UNSET_INDEX;
    Source* weight_source = nullptr;
    for (std::size_t index = 0; index != weight_inputs.size(); ++index) {
        auto const& input = *weight_inputs[index];
        if (input.semantic == "JOINT" && joint_input == UNSET_INDEX) {
            joint_input = UNSET_INDEX;
            if (input.source[0] == '#' && joint_source->id == input.source.c_str() + 1) {
                joint_input = index;
            }
        } else if (input.semantic == "WEIGHT" && weight_input == UNSET_INDEX) {
            weight_input = UNSET_INDEX;
            if (input.source[0] == '#') {
                if (auto* const found = find_source(sources_begin, sources_end, input.source.c_str() + 1)) {
                    weight_input = index;
                    weight_source = found;
                }
            }
        }
        if (joint_input != UNSET_INDEX && weight_input != UNSET_INDEX) {
            break;
        }
    }
    if (weight_source == nullptr || joint_input != 0 || weight_input != 1) {
        return;
    }
    auto const* const weight_values = weight_source->decode_weight_values();
    if (weight_values == nullptr) {
        return;
    }
    auto const count = weights->count;
    if (weights->vertex_counts.size() != count) {
        return;
    }
    if (count == 0) {
        if (!weights->indices.empty()) {
            return;
        }
    } else {
        std::uint64_t total = 0;
        for (std::uint32_t vertex = 0; vertex != count; ++vertex) {
            total += weights->vertex_counts[vertex];
        }
        if (weights->indices.size() != total << 1) {
            return;
        }
        std::size_t pair_index = 0;
        for (std::uint32_t vertex = 0; vertex != count; ++vertex) {
            for (std::uint32_t influence = 0; influence != weights->vertex_counts[vertex]; ++influence) {
                auto const joint_index = weights->indices[pair_index];
                auto const weight_index = weights->indices[pair_index + 1];
                if (!(joint_names.size() > joint_index && weight_values->size() > weight_index)) {
                    return;
                }
                pair_index += 2;
            }
        }
    }
    auto const joint_count = joint_names.size();
    log_verbose("DecodeSkinning: OK found %d joints\n", joint_count);
    mesh->resize_parts(static_cast<std::int32_t>(joint_count), 0);
    auto const part_total = static_cast<std::int32_t>(joint_count);
    for (std::int32_t joint = 0; joint < part_total; ++joint) {
        auto* const parts = mesh->part_count != 0 ? mesh->parts.data() : nullptr;
        auto& part = parts[joint];
        part.name = joint_names[joint];
        Matrix4x3rm<float> transform;
        convert_to_matrix4x3rm(inverse_binds[joint], transform);
        part.transform = transform;
    }
    auto const source_vertices = geometry->mesh->get_vertex_count();
    mesh->resize_skinning_weights(source_vertices, 0);
    auto* const skinning = mesh->skinning_weight_count != 0 ? mesh->skinning_weights.data() : nullptr;
    if (count != 0) {
        geometry->assign_weights(*weights, *weight_values, joint_count, source_vertices, skinning);
    }
    for (std::int32_t vertex = 0; vertex != source_vertices; ++vertex) {
        auto& entry = skinning[vertex];
        std::array<float, 4> kept{};
        for (std::size_t index = 0; index != 4; ++index) {
            auto& influence = entry.influences[index];
            if (influence.bone < 0 || influence.weight <= 0.0f) {
                influence.bone = -1;
                influence.weight = 0.0f;
                kept[index] = 0.0f;
            } else {
                kept[index] = influence.weight;
            }
        }
        entry.sort_by_weight();
        auto sum = kept[0] + 0.0f;
        sum = sum + kept[1];
        sum = sum + kept[2];
        sum = sum + kept[3];
        ASSERT(sum != 0.0f);
        if (sum != 1.0f && sum >= MINIMUM_VECTOR_LENGTH) {
            for (auto& influence : entry.influences) {
                if (influence.weight != 0.0f) {
                    influence.weight = influence.weight / sum;
                }
            }
        }
    }
    auto const vertex_total = mesh->get_vertex_count();
    if (vertex_total < 1) {
        return;
    }
    apply_bind_shape(mesh, bind_shape, static_cast<std::uint32_t>(vertex_total));
}

void append_binding(StandardMesh* mesh, std::size_t index, bool single_skin, MaterialBindings const& binding, MaterialCatalog* catalog,
                    MaterialRemap& remap) {
    auto* const geometry_object = binding.geometry.get();
    if (geometry_object == nullptr) {
        return;
    }
    auto const held = IntrusivePointer<RefObject>::retained(geometry_object);
    auto const* const geometry = static_cast<ConvertedGeometry const*>(geometry_object);
    auto* const source = geometry->mesh.get();
    auto const destination_vertices = mesh->get_vertex_count();
    auto const destination_faces = static_cast<StandardFaceList*>(mesh->node_container())->face_count();
    auto const source_vertices = source->get_vertex_count();
    auto const source_faces = static_cast<StandardFaceList*>(source->node_container())->face_count();
    if ((INT32_MAX ^ destination_vertices) < source_vertices || (INT32_MAX ^ destination_faces) < source_faces) {
        return;
    }
    mesh->resize_vertices(wrapped_sum(source_vertices, destination_vertices), true);
    for (std::int32_t vertex_index = 0; vertex_index < source_vertices; ++vertex_index) {
        Vertex vertex;
        source->get_vertex(vertex_index, &vertex);
        mesh->set_vertex(wrapped_sum(destination_vertices, vertex_index), vertex);
    }
    remap.clear();
    mesh->resize_node_entries(wrapped_sum(source_faces, destination_faces), true);
    for (std::int32_t face = 0; face < source_faces; ++face) {
        auto* const source_entry = static_cast<StandardFaceList*>(source->node_container())->face(face);
        StandardFace entry = *source_entry;
        entry.vertices[0] = wrapped_sum(entry.vertices[0], destination_vertices);
        entry.vertices[1] = wrapped_sum(entry.vertices[1], destination_vertices);
        entry.vertices[2] = wrapped_sum(entry.vertices[2], destination_vertices);
        auto* const material = entry.material.get();
        if (material != nullptr) {
            auto const position = remap.lower_bound(material);
            if (position != remap.end() && !(material < position->first.get())) {
                entry.material = IntrusivePointer<RefObject>::retained(position->second.get());
            } else {
                auto mapped = binding.resolve_material(material, catalog);
                auto key = IntrusivePointer<RefObject>::retained(material);
                auto value = IntrusivePointer<RefObject>::retained(mapped.get());
                remap.emplace_hint(position, std::move(key), std::move(value));
                entry.material = mapped;
            }
        }
        mesh->set_node_entry(wrapped_sum(face, destination_faces), entry);
    }
    if (binding.controller == nullptr) {
        return;
    }
    if (!(index == 0 && single_skin) || destination_vertices != 0) {
        return;
    }
    auto const* const skin = binding.controller->skin.get();
    if (skin == nullptr) {
        return;
    }
    auto const* const weights = skin->vertex_weights.get();
    if (weights == nullptr) {
        return;
    }
    if (geometry->vertex_sets.size() > weights->count) {
        return;
    }
    decode_skinning(mesh, geometry, skin, weights);
}
}

IntrusivePointer<StandardMesh> NodeConversionContext::build_instance_mesh(std::vector<MaterialBindings> const* bindings, char const* name, MaterialCatalog* catalog, bool skinned) {
    if (bindings->empty()) {
        return {};
    }
    for (auto const& entry : mesh_cache) {
        if (entry.bindings.size() != bindings->size() || entry.bindings.empty()) {
            continue;
        }
        auto const all_bindings_cached = std::all_of(bindings->begin(), bindings->end(), [&](MaterialBindings const& query) {
            return std::any_of(entry.bindings.begin(), entry.bindings.end(), [&](MaterialBindings const& cached) {
                return cached.geometry == query.geometry && cached.controller == query.controller && cached.targets == query.targets;
            });
        });
        if (!all_bindings_cached) {
            continue;
        }
        if (entry.mesh->name == name) {
            return IntrusivePointer<StandardMesh>::retained(entry.mesh.get());
        }
    }
    MaterialRemap remap;
    auto* const created = new StandardMesh();
    IntrusivePointer<StandardMesh> mesh(created);
    created->set_name_text(name);
    auto const single_skin = skinned && bindings->size() == 1;
    for (std::size_t index = 0; index != bindings->size(); ++index) {
        append_binding(created, index, single_skin, (*bindings)[index], catalog, remap);
    }
    {
        MeshCacheEntry entry;
        entry.mesh = IntrusivePointer<StandardMesh>::retained(created);
        entry.bindings.reserve(bindings->size());
        for (auto const& binding : *bindings) {
            entry.bindings.emplace_back(binding);
        }
        mesh_cache.push_back(entry);
    }
    remap.clear();
    return mesh;
}

namespace {
enum class NodeShape {
    geometry_only,
    geometry_with_instances,
    single_controller,
    single_node,
    single_camera,
    single_light,
    general,
};

NodeShape node_shape(Node const& source) {
    auto const& geometries = source.instance_geometries;
    auto const& controllers = source.instance_controllers;
    auto const& cameras = source.instance_cameras;
    auto const& lights = source.instance_lights;
    auto const& nodes = source.instance_nodes;
    if (!geometries.empty()) {
        if (controllers.empty() && cameras.empty() && lights.empty() && nodes.empty()) {
            return NodeShape::geometry_only;
        }
        return NodeShape::geometry_with_instances;
    }
    if (controllers.size() == 1 && cameras.empty() && lights.empty() && nodes.empty()) {
        return NodeShape::single_controller;
    }
    if (!controllers.empty()) {
        return NodeShape::general;
    }
    if (cameras.empty() && lights.empty() && nodes.size() == 1) {
        return NodeShape::single_node;
    }
    if (cameras.size() == 1 && lights.empty() && nodes.empty()) {
        return NodeShape::single_camera;
    }
    if (cameras.empty() && lights.size() == 1 && nodes.empty()) {
        return NodeShape::single_light;
    }
    return NodeShape::general;
}

void attach_new_owner(engine::Node* node) {
    auto owner = create_node_owner();
    node->set_owner(owner);
}

void register_joint(std::map<std::string, IntrusivePointer<engine::Node>>* joints, Node const* source, engine::Node* node) {
    if (joints == nullptr || source->type != NodeType::joint) {
        return;
    }
    auto const& key_source = source->sid.empty() ? (source->name.empty() ? source->sid : source->name) : source->sid;
    std::string const key = key_source;
    if (key.empty()) {
        return;
    }
    if (joints->find(key) != joints->end()) {
        return;
    }
    joints->emplace(key, IntrusivePointer<engine::Node>::retained(node));
}

struct NodeConversion {
    NodeConversionContext* context;
    ColladaDocument const* document;
    Node const* source;
    Model* model;
    std::map<std::string, IntrusivePointer<RefObject>> const* geometries;
    MaterialCatalog* catalog;
    std::map<std::string, IntrusivePointer<engine::Node>>* joints;

    void convert_instance_controller_into(engine::Node* target, InstanceController const* instance) const {
        context->convert_instance_controller(document->controllers.data(), document->controllers.data() + document->controllers.size(), target, source,
                                             instance, geometries, catalog, joints);
    }

    void convert_instance_camera_into(engine::Node* target, InstanceUrl const* instance) const {
        convert_instance_camera(document->cameras.data(), document->cameras.data() + document->cameras.size(), source, instance, target);
    }

    void convert_instance_light_into(engine::Node* target, InstanceUrl const* instance) const {
        convert_instance_light(document->lights.data(), document->lights.data() + document->lights.size(), source, instance, target);
    }

    void attach_child(engine::Node* child, engine::Node* node) const {
        model->add_node(child);
        child->assign_parent(node);
    }

    void convert_instance_children(engine::Node* node) const {
        for (auto const& instance : source->instance_controllers) {
            auto child = create_node();
            attach_new_owner(child.get());
            convert_instance_controller_into(child.get(), instance.get());
            attach_child(child.get(), node);
        }
        for (auto const& instance : source->instance_nodes) {
            auto child = create_node();
            context->convert_instance_node(document, child.get(), instance.get(), model, geometries, catalog, joints);
            attach_child(child.get(), node);
        }
        for (auto const& instance : source->instance_cameras) {
            auto child = create_node();
            auto transform = create_camera_transform();
            child->set_camera_transform(transform);
            convert_instance_camera_into(child.get(), instance.get());
            attach_child(child.get(), node);
        }
        for (auto const& instance : source->instance_lights) {
            auto child = create_node();
            auto light = make_default_light();
            child->set_light(light);
            convert_instance_light_into(child.get(), instance.get());
            attach_child(child.get(), node);
        }
    }
};
}

void NodeConversionContext::apply_transforms(Node const* source, engine::Node* node) {
    node->set_name(source->name);
    if (!source->transforms.empty()) {
        Matrix4x4<double> matrix;
        combined_transform(&source->transforms, &matrix);
        set_key_frames_from_matrix(&matrix, node, 0.0);
    }
    register_instance(source, node);
}

void NodeConversionContext::convert_node(ColladaDocument const* document, Node const* source, engine::Node* parent, Model* model,
                                         std::map<std::string, IntrusivePointer<RefObject>> const* geometries, MaterialCatalog* catalog,
                                         std::map<std::string, IntrusivePointer<engine::Node>>* joints) {
    NodeConversion const conversion{.context = this,
                                    .document = document,
                                    .source = source,
                                    .model = model,
                                    .geometries = geometries,
                                    .catalog = catalog,
                                    .joints = joints};
    auto created = create_node();
    auto* const node = created.get();
    switch (node_shape(*source)) {
    case NodeShape::geometry_only:
        attach_new_owner(node);
        apply_transforms(source, node);
        convert_instance_geometries(node, source, &source->instance_geometries, geometries, catalog);
        break;
    case NodeShape::geometry_with_instances:
        attach_new_owner(node);
        apply_transforms(source, node);
        convert_instance_geometries(node, source, &source->instance_geometries, geometries, catalog);
        conversion.convert_instance_children(node);
        break;
    case NodeShape::single_controller:
        attach_new_owner(node);
        apply_transforms(source, node);
        conversion.convert_instance_controller_into(node, source->instance_controllers.front().get());
        break;
    case NodeShape::single_node:
        apply_transforms(source, node);
        convert_instance_node(document, node, source->instance_nodes.front().get(), model, geometries, catalog, joints);
        break;
    case NodeShape::single_camera: {
        auto transform = create_camera_transform();
        node->set_camera_transform(transform);
        apply_transforms(source, node);
        conversion.convert_instance_camera_into(node, source->instance_cameras.front().get());
        break;
    }
    case NodeShape::single_light: {
        auto light = make_default_light();
        node->set_light(light);
        apply_transforms(source, node);
        conversion.convert_instance_light_into(node, source->instance_lights.front().get());
        break;
    }
    case NodeShape::general:
        register_joint(joints, source, node);
        apply_transforms(source, node);
        conversion.convert_instance_children(node);
        break;
    }
    model->add_node(node);
    node->assign_parent(parent);
    for (auto const& child : source->children) {
        convert_node(document, child.get(), node, model, geometries, catalog, joints);
    }
}

void NodeConversionContext::register_instance(Node const* source, engine::Node* node) {
    auto& entry = instances[source];
    auto retained = IntrusivePointer<engine::Node>::retained(node);
    entry.nodes.push_back(std::move(retained));
}
}
