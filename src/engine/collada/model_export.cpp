#include "engine/collada/model_export.hpp"

#include "engine/allege.hpp"
#include "engine/collada/export_identifiers.hpp"
#include "engine/collada/file_path_text_order.hpp"
#include "engine/collada/matrix_transform.hpp"
#include "engine/collada/mesh_material_ids.hpp"
#include "engine/collada/model_conversion.hpp"
#include "engine/collada/temp_export_node.hpp"
#include "engine/exact_vector2_order.hpp"
#include "engine/exact_vector3_order.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/model.hpp"
#include "engine/node_cache.hpp"
#include "engine/standard_face_material_less.hpp"
#include "engine/vertex.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine::collada {
namespace {
constexpr std::uint32_t MAXIMUM_VERTEX_COUNT = 0xfffffffe;

struct FaceList {
    std::vector<StandardFace> entries;

    void append(StandardFace const& source) {
        entries.push_back(source);
    }
};

struct MeshSources {
    Source* position = nullptr;
    Source* normal = nullptr;
    Source* texture = nullptr;
    Source* second_texture = nullptr;
    Source* color = nullptr;
};

Input& add_input(std::vector<std::unique_ptr<Input>>& inputs) {
    inputs.push_back(std::make_unique<Input>());
    return *inputs.back();
}
}

Source& ModelExport::build_vector3_source(collada::Mesh& mesh, Vector3Indices const& table, bool reserve_values) {
    auto& source = mesh.add_source(identifiers);
    auto& array = source.add_float_array(identifiers);
    auto const size = table.values.size();
    ASSERT(size < std::size_t((UINT32_MAX - 1) / 3));
    if (reserve_values) {
        array.values.reserve(size * 3);
    } else {
        array.count = static_cast<std::uint32_t>(size * 3);
    }
    for (auto const& value : table.values) {
        array.values.push_back(static_cast<double>(value.x));
        array.values.push_back(static_cast<double>(value.y));
        array.values.push_back(static_cast<double>(value.z));
    }
    if (reserve_values) {
        array.count = static_cast<std::uint32_t>(array.values.size());
    }
    auto& accessor = source.add_accessor(identifiers);
    accessor.count = static_cast<std::uint32_t>(size);
    accessor.stride = 3;
    accessor.add_parameter("X");
    accessor.add_parameter("Y");
    accessor.add_parameter("Z");
    return source;
}

namespace {
bool has_texture_coordinates(Vector2Indices const& table) {
    auto const size = table.values.size();
    if (size > 1) {
        return true;
    }
    if (size != 1) {
        return false;
    }
    auto const& first = table.values[0];
    if (first.x != 0.0f) {
        return true;
    }
    return !(first.y == 0.0f);
}
}

Source& ModelExport::build_vector2_source(collada::Mesh& mesh, Vector2Indices const& table) {
    auto& source = mesh.add_source(identifiers);
    auto& array = source.add_float_array(identifiers);
    auto const size = table.values.size();
    ASSERT(size < std::size_t((UINT32_MAX - 1) / 2));
    array.count = static_cast<std::uint32_t>(size * 2);
    for (auto const& value : table.values) {
        array.values.push_back(static_cast<double>(value.x));
        array.values.push_back(static_cast<double>(value.y));
    }
    auto& accessor = source.add_accessor(identifiers);
    accessor.count = static_cast<std::uint32_t>(size);
    accessor.stride = 2;
    accessor.add_parameter("S");
    accessor.add_parameter("T");
    return source;
}

Source& ModelExport::build_color_source(collada::Mesh& mesh, IdentifierIndices const& table) {
    auto& source = mesh.add_source(identifiers);
    auto& array = source.add_float_array(identifiers);
    auto const size = table.values.size();
    ASSERT(size < std::size_t((UINT32_MAX - 3) / 4));
    array.count = static_cast<std::uint32_t>(size * 4);
    for (auto const color : table.values) {
        array.values.push_back(static_cast<double>(static_cast<float>(color & 0xffU) / 255.0f));
        array.values.push_back(static_cast<double>(static_cast<float>((color >> 8) & 0xffU) / 255.0f));
        array.values.push_back(static_cast<double>(static_cast<float>((color >> 16) & 0xffU) / 255.0f));
        array.values.push_back(static_cast<double>(static_cast<float>(color >> 24) / 255.0f));
    }
    auto& accessor = source.add_accessor(identifiers);
    accessor.count = static_cast<std::uint32_t>(table.values.size());
    accessor.stride = 4;
    accessor.add_parameter("R");
    accessor.add_parameter("G");
    accessor.add_parameter("B");
    accessor.add_parameter("A");
    return source;
}

namespace {
void add_source_input(std::vector<std::unique_ptr<Input>>& inputs, char const* semantic, std::uint32_t offset, std::string const& source_identifier) {
    auto& input = add_input(inputs);
    input.semantic.assign(semantic);
    input.offset = offset;
    input.has_offset = true;
    input.source = "#" + source_identifier;
}

void build_triangles(ModelExport& state, MeshBase* mesh, collada::Mesh& converted, MeshSources const& sources, Vector3Indices& positions,
                     Vector3Indices& normals, Vector2Indices& texture_coordinates, IdentifierIndices& colors) {
    FaceList faces;
    auto const face_count = static_cast<StandardFaceList*>(mesh->node_container())->face_count();
    for (std::int32_t index = 0; index < face_count; ++index) {
        auto* const container = mesh->node_container();
        auto* const face = container->face(index);
        faces.append(*face);
    }
    std::sort(faces.entries.begin(), faces.entries.end(), StandardFaceMaterialLess{});
    if (face_count < 1) {
        return;
    }
    auto& identifiers = state.identifiers;
    for (std::int32_t start = 0; start < face_count;) {
        auto* const material = faces.entries[static_cast<std::size_t>(start)].material.get();
        auto end = start + 1;
        while (end < face_count && faces.entries[static_cast<std::size_t>(end)].material.get() == material) {
            ++end;
        }
        auto const length = end - start;
        auto const material_identifier = identifiers.identifier(material, MATERIAL_PREFIX);
        state.mesh_materials.entry_for(mesh).push_back(material_identifier);
        auto triangles = std::make_unique<Triangles>();
        triangles->count = static_cast<std::uint32_t>(length);
        add_source_input(triangles->inputs, "VERTEX", 0, identifiers.identifier(&converted.vertices, "Vertices"));
        add_source_input(triangles->inputs, "NORMAL", 1, identifiers.identifier(sources.normal, "Source"));
        std::uint32_t offset = 2;
        if (sources.texture != nullptr) {
            add_source_input(triangles->inputs, "TEXCOORD", offset, identifiers.identifier(sources.texture, "Source"));
            ++offset;
        }
        if (sources.second_texture != nullptr) {
            add_source_input(triangles->inputs, "TEXCOORD", offset, identifiers.identifier(sources.second_texture, "Source"));
            ++offset;
        }
        if (sources.color != nullptr) {
            add_source_input(triangles->inputs, "COLOR", offset, identifiers.identifier(sources.color, "Source"));
        }
        triangles->material = identifiers.identifier(material, MATERIAL_PREFIX);
        for (auto triangle = start; triangle != end; ++triangle) {
            auto const& entry = faces.entries[static_cast<std::size_t>(triangle)];
            for (auto const vertex_index : entry.vertices) {
                Vertex vertex;
                mesh->get_vertex(static_cast<std::uint32_t>(vertex_index), &vertex);
                triangles->indices.push_back(static_cast<std::uint32_t>(positions.index_or_add(vertex.position)));
                triangles->indices.push_back(static_cast<std::uint32_t>(normals.index_or_add(vertex.normal)));
                if (sources.texture != nullptr) {
                    triangles->indices.push_back(static_cast<std::uint32_t>(texture_coordinates.index_or_add(vertex.texture_coordinates[0])));
                }
                if (sources.color != nullptr) {
                    triangles->indices.push_back(static_cast<std::uint32_t>(colors.index_or_add(vertex.color)));
                }
            }
        }
        auto* slot = &converted.triangles;
        while (*slot != nullptr) {
            slot = &(*slot)->next;
        }
        *slot = std::move(triangles);
        start = end;
    }
}
}

void ModelExport::export_geometries() {
    for (auto const& mesh : model->meshes) {
        auto geometry = std::make_unique<Geometry>();
        geometry->id = identifiers.identifier(mesh.get(), MESH_PREFIX);
        document->geometry_library.geometries.push_back(std::move(geometry));
        auto& added = *document->geometry_library.geometries.back();
        added.name = mesh->name;
        added.mesh = std::make_unique<collada::Mesh>();
        auto& converted = *added.mesh;
        Vector3Indices positions(MAXIMUM_VERTEX_COUNT);
        Vector3Indices normals(MAXIMUM_VERTEX_COUNT);
        Vector2Indices texture_coordinates(MAXIMUM_VERTEX_COUNT);
        Vector2Indices second_texture_coordinates(MAXIMUM_VERTEX_COUNT);
        IdentifierIndices colors(MAXIMUM_VERTEX_COUNT);
        converted.vertices.id = identifiers.identifier(&converted.vertices, "Vertices");
        auto const vertex_count = mesh->get_vertex_count();
        if (vertex_count == 0) {
            continue;
        }
        for (std::int32_t index = 0; index < vertex_count; ++index) {
            Vertex vertex;
            mesh->get_vertex(static_cast<std::uint32_t>(index), &vertex);
            positions.index_or_add(vertex.position);
            normals.index_or_add(vertex.normal);
            texture_coordinates.index_or_add(vertex.texture_coordinates[0]);
            if (has_flag(attributes, ColladaExportAttribute::second_texture_coordinates)) {
                second_texture_coordinates.index_or_add(vertex.texture_coordinates[1]);
            }
            if (has_flag(attributes, ColladaExportAttribute::color)) {
                colors.index_or_add(vertex.color);
            }
        }
        MeshSources sources;
        sources.position = &build_vector3_source(converted, positions, true);
        sources.normal = &build_vector3_source(converted, normals, false);
        if (has_texture_coordinates(texture_coordinates)) {
            sources.texture = &build_vector2_source(converted, texture_coordinates);
        }
        if (has_flag(attributes, ColladaExportAttribute::second_texture_coordinates) && has_texture_coordinates(second_texture_coordinates)) {
            sources.second_texture = &build_vector2_source(converted, second_texture_coordinates);
        }
        if (has_flag(attributes, ColladaExportAttribute::color) && !colors.values.empty()) {
            sources.color = &build_color_source(converted, colors);
        }
        auto& vertex_input = add_input(converted.vertices.inputs);
        vertex_input.semantic.assign("POSITION");
        vertex_input.source = "#" + identifiers.identifier(sources.position, "Source");
        build_triangles(*this, mesh.get(), converted, sources, positions, normals, texture_coordinates, colors);
    }
}

namespace {
constexpr std::uint32_t surface_flags = 0x30000;

constexpr std::array<float, 4> OPAQUE_BLACK = {0.0f, 0.0f, 0.0f, 1.0f};

std::array<float, 4> unpack_color(std::uint32_t color) {
    return {
        static_cast<float>(color & 0xffU) / 255.0f,
        static_cast<float>((color >> 8) & 0xffU) / 255.0f,
        static_cast<float>((color >> 16) & 0xffU) / 255.0f,
        static_cast<float>(color >> 24) / 255.0f,
    };
}
}

void ModelExport::export_images() {
    for (auto const& object : model->materials) {
        if (object == nullptr) {
            continue;
        }
        auto* const material = static_cast<engine::Material*>(object.get());
        if (material->texture.text.empty()) {
            continue;
        }
        if (images.find(material->texture) != images.end()) {
            continue;
        }
        images.emplace(material->texture, identifiers.identifier(nullptr, "Image"));
    }
    for (auto const& entry : images) {
        document->images.push_back(std::make_unique<Image>());
        auto& image = *document->images.back();
        image.id = entry.second;
        FilePath const path = entry.first;
        if (path.text.c_str()[0] == '/') {
            image.init_from.assign("file://");
            image.init_from.append(entry.first.text.data(), entry.first.text.size());
        } else {
            image.init_from = entry.first.text;
        }
    }
}

void ModelExport::export_materials() {
    auto const count = static_cast<std::int32_t>(model->material_count());
    for (std::int32_t index = 0; index < count; ++index) {
        auto* const material = model->material_at(index);
        auto effect = std::make_unique<Effect>();
        effect->id = identifiers.identifier(effect.get(), "Effect");
        effect->phong = std::make_unique<Shading>();
        auto& shading = *effect->phong;
        shading.diffuse.color = std::make_unique<std::array<float, 4>>(unpack_color(material->color));
        shading.ambient.color = std::make_unique<std::array<float, 4>>(unpack_color(material->color));
        if ((material->flags & surface_flags) != 0) {
            shading.specular.color = std::make_unique<std::array<float, 4>>(OPAQUE_BLACK);
        } else {
            shading.specular.color = std::make_unique<std::array<float, 4>>(unpack_color(material->specular_color()));
        }
        shading.emission.color = std::make_unique<std::array<float, 4>>(OPAQUE_BLACK);
        double shininess = 0.0;
        if ((material->flags & surface_flags) == 0) {
            shininess = static_cast<double>(static_cast<std::uint32_t>(material->shininess()));
        }
        shading.shininess = shininess;
        shading.has_shininess = true;
        if (!material->texture.text.empty()) {
            auto const found = images.find(material->texture);
            if (found != images.end()) {
                auto const& image_identifier = found->second;
                effect->new_params.push_back(std::make_unique<NewParam>());
                auto& sampler_parameter = *effect->new_params.back();
                sampler_parameter.sid = image_identifier;
                sampler_parameter.sid.append("-sampler");
                sampler_parameter.sampler = std::make_unique<Sampler2D>();
                sampler_parameter.sampler->source = image_identifier;
                sampler_parameter.sampler->source.append("-surface");
                effect->new_params.push_back(std::make_unique<NewParam>());
                auto& surface_parameter = *effect->new_params.back();
                surface_parameter.sid = image_identifier;
                surface_parameter.sid.append("-surface");
                surface_parameter.surface = std::make_unique<Surface>();
                surface_parameter.surface->type.assign("2D");
                surface_parameter.surface->init_from = image_identifier;
                if (effect->lambert != nullptr) {
                    effect->lambert->attach_texture(image_identifier);
                }
                if (effect->phong != nullptr) {
                    effect->phong->attach_texture(image_identifier);
                }
            }
        }
        auto element = std::make_unique<collada::Material>();
        element->id = identifiers.identifier(material, MATERIAL_PREFIX);
        element->name.assign(material->name.c_str());
        element->effect_url.clear();
        element->effect_url.push_back('#');
        element->effect_url.append(effect->id.data(), effect->id.size());
        document->material_library.materials.push_back(std::move(element));
        document->effect_library.effects.push_back(std::move(effect));
    }
}

namespace {
constexpr auto LINEAR_NAME = "LINEAR";

constexpr std::uint32_t MATRIX_STRIDE = 16;
}

void ModelExport::add_time(std::vector<double>& times, double time) {
    for (auto const existing : times) {
        if (existing == time) {
            return;
        }
    }
    times.push_back(time);
}

void ModelExport::convert_scene_node(TempExportNode& source, collada::Node& target) {
    auto* const node = source.node.get();
    target.id = identifiers.identifier(node, "Node");
    target.name = node->name;
    NodeCache cache;
    {
        auto runtime = cache.acquire(node);
        runtime->update(0.0);
        auto matrix_transform = std::make_unique<MatrixTransform>();
        auto* const owner = node->owner.get();
        if (owner != nullptr && owner->mesh != nullptr) {
            auto* const mesh = owner->mesh.get();
            target.instance_geometries.push_back(std::make_unique<InstanceGeometry>());
            auto& instance = *target.instance_geometries.back();
            instance.url = "#" + identifiers.identifier(mesh, MESH_PREFIX);
            auto const* const materials = mesh_materials.find(mesh);
            if (materials != nullptr && !materials->empty()) {
                instance.bind_material = std::make_unique<BindMaterial>();
                for (auto const& symbol : *materials) {
                    auto& bind_material = *target.instance_geometries.back()->bind_material;
                    bind_material.instance_materials.push_back(std::make_unique<InstanceMaterial>());
                    auto& item = *bind_material.instance_materials.back();
                    item.symbol = symbol;
                    item.target = "#" + symbol;
                }
            }
        }
        auto const* const camera = node->camera_transform.get();
        if (camera != nullptr) {
            target.instance_cameras.push_back(std::make_unique<InstanceUrl>());
            target.instance_cameras.back()->url = "#" + identifiers.identifier(camera, "Camera");
            runtime->local *= *camera;
        }
        Matrix4x4<float> matrix;
        convert_to_matrix4x4<float, float>(runtime->local, matrix);
        Matrix4x4<double> converted;
        matrix_transform->sid.assign("matrix");
        convert_matrix4x4<double, float>(matrix, converted);
        matrix_transform->values = column_major_values(converted);
        target.transforms.push_back(std::move(matrix_transform));
    }
}

void ModelExport::convert_export_node(TempExportNode& source, collada::Node& target) {
    if (source.node.get() == nullptr) {
        target.id = identifiers.identifier(&source, "Node");
    } else {
        convert_scene_node(source, target);
    }
    for (auto const& child : source.children) {
        target.children.push_back(std::make_unique<collada::Node>());
        convert_export_node(*child.get(), *target.children.back());
    }
}

void ModelExport::export_node_animation(NodeCache& cache, engine::Node* node) {
    std::vector<double> times;
    std::vector<Matrix4x4<float>> matrices;
    auto runtime = cache.acquire(node);
    auto const rotation_count = static_cast<std::uint32_t>(node->rotation_keys.size());
    if (static_cast<std::int32_t>(rotation_count) >= 1) {
        for (std::uint32_t index = 0; index != rotation_count; ++index) {
            add_time(times, node->rotation_keys[index].time);
        }
    }
    auto const scale_count = static_cast<std::uint32_t>(node->scale_keys.size());
    if (static_cast<std::int32_t>(scale_count) >= 1) {
        for (std::uint32_t index = 0; index != scale_count; ++index) {
            add_time(times, node->scale_keys[index].time);
        }
    }
    auto const translation_count = static_cast<std::uint32_t>(node->translation_keys.size());
    if (static_cast<std::int32_t>(translation_count) >= 1) {
        for (std::uint32_t index = 0; index != translation_count; ++index) {
            add_time(times, node->translation_keys[index].time);
        }
    }
    matrices.reserve(times.size());
    ASSERT(times.size() <= std::size_t(INT32_MAX) - 1);
    for (auto const time : times) {
        runtime->update(time);
        Matrix4x4<float> matrix;
        convert_to_matrix4x4<float, float>(runtime->local, matrix);
        matrices.push_back(matrix);
    }
    auto& animations = document->animation_library.animations;
    animations.push_back(std::make_unique<Animation>());
    auto& animation = *animations.back();
    animation.id = identifiers.identifier(node, "Animation");
    animation.name = node->name;
    animation.animations.push_back(std::make_unique<Animation>());
    auto& nested = *animation.animations.back();
    std::string const base = identifiers.identifier(node, "Node");
    std::string input_identifier = base;
    input_identifier.append("-Matrix-animation-input");
    std::string output_identifier = base;
    output_identifier.append("-Matrix-animation-output-transform");
    std::string interpolation_identifier = base;
    interpolation_identifier.append("-Interpolations");
    std::string sampler_identifier = base;
    sampler_identifier.append("-Matrix-animation-transform");

    nested.sources.push_back(std::make_unique<Source>());
    auto& time_source = *nested.sources.back();
    time_source.id = input_identifier;
    time_source.float_array = std::make_unique<FloatArray>();
    time_source.float_array->id = input_identifier;
    time_source.float_array->id.append("-array");
    time_source.float_array->count = static_cast<std::uint32_t>(times.size());
    time_source.float_array->values.assign(times.begin(), times.end());
    time_source.technique_common = std::make_unique<TechniqueCommon>();
    time_source.technique_common->accessor = std::make_unique<Accessor>();
    auto& time_accessor = *time_source.technique_common->accessor;
    time_accessor.source.assign("#");
    time_accessor.source.append(time_source.float_array->id.data(), time_source.float_array->id.size());
    time_accessor.count = static_cast<std::uint32_t>(times.size());
    time_accessor.add_parameter();
    time_accessor.params.back()->name.assign("TIME");
    time_accessor.params.back()->type.assign(FLOAT_TYPE);

    nested.sources.push_back(std::make_unique<Source>());
    auto& output_source = *nested.sources.back();
    output_source.id = output_identifier;
    output_source.float_array = std::make_unique<FloatArray>();
    output_source.float_array->id = output_identifier;
    output_source.float_array->id.append("-array");
    ASSERT(matrices.size() < std::size_t(INT32_MAX / 16));
    auto const value_count = static_cast<std::uint32_t>(matrices.size() * 16);
    output_source.float_array->count = value_count;
    output_source.float_array->values.reserve(value_count);
    for (auto const& matrix : matrices) {
        auto const components = column_major_values(matrix);
        for (std::size_t column = 0; column != 4; ++column) {
            output_source.float_array->values.push_back(static_cast<double>(components[column]));
            output_source.float_array->values.push_back(static_cast<double>(components[column + 4]));
            output_source.float_array->values.push_back(static_cast<double>(components[column + 8]));
            output_source.float_array->values.push_back(static_cast<double>(components[column + 12]));
        }
    }
    output_source.technique_common = std::make_unique<TechniqueCommon>();
    output_source.technique_common->accessor = std::make_unique<Accessor>();
    auto& output_accessor = *output_source.technique_common->accessor;
    output_accessor.source.assign("#");
    output_accessor.source.append(output_source.float_array->id.data(), output_source.float_array->id.size());
    output_accessor.count = static_cast<std::uint32_t>(matrices.size());
    output_accessor.stride = MATRIX_STRIDE;
    output_accessor.add_parameter();
    output_accessor.params.back()->type.assign("float4x4");

    nested.sources.push_back(std::make_unique<Source>());
    auto& interpolation_source = *nested.sources.back();
    interpolation_source.id = interpolation_identifier;
    interpolation_source.name_array = std::make_unique<NameArray>();
    auto& name_array = *interpolation_source.name_array;
    name_array.id = interpolation_identifier;
    name_array.id.append("-array");
    name_array.count = static_cast<std::uint32_t>(times.size());
    for (auto index = times.size(); index != 0; --index) {
        name_array.names.emplace_back(LINEAR_NAME);
    }
    interpolation_source.technique_common = std::make_unique<TechniqueCommon>();
    interpolation_source.technique_common->accessor = std::make_unique<Accessor>();
    auto& interpolation_accessor = *interpolation_source.technique_common->accessor;
    interpolation_accessor.source.assign("#");
    interpolation_accessor.source.append(name_array.id.data(), name_array.id.size());
    interpolation_accessor.count = name_array.count;
    interpolation_accessor.add_parameter();
    interpolation_accessor.params.back()->type.assign("name");

    nested.samplers.push_back(std::make_unique<Sampler>());
    auto& sampler = *nested.samplers.back();
    sampler.id = sampler_identifier;
    sampler.add_input("INPUT", input_identifier);
    sampler.add_input("OUTPUT", output_identifier);
    sampler.add_input("INTERPOLATION", interpolation_identifier);

    nested.channels.push_back(std::make_unique<Channel>());
    auto& channel = *nested.channels.back();
    channel.source.assign("#");
    channel.source.append(sampler_identifier.data(), sampler_identifier.size());
    channel.target = base;
    channel.target.append("/matrix");
}

void ModelExport::export_cameras() {
    for (auto const& node : model->nodes) {
        auto const* const camera = node->camera_transform.get();
        if (camera == nullptr) {
            continue;
        }
        auto& cameras = document->cameras;
        cameras.push_back(nullptr);
        cameras.back() = std::make_unique<Camera>();
        cameras.back()->name = node->name;
        cameras.back()->id = identifiers.identifier(camera, "Camera");
    }
}

void ModelExport::export_animations() {
    NodeCache cache;
    for (auto const& node : model->nodes) {
        if (static_cast<std::int32_t>(node->rotation_keys.size()) <= 1 && static_cast<std::int32_t>(node->translation_keys.size()) <= 1 &&
            static_cast<std::int32_t>(node->scale_keys.size()) < 2) {
            continue;
        }
        export_node_animation(cache, node.get());
    }
}

void ModelExport::export_scene() {
    document->visual_scene_library.visual_scenes.push_back(std::make_unique<VisualScene>());
    auto& visual_scene = *document->visual_scene_library.visual_scenes.back();
    visual_scene.id = identifiers.identifier(&visual_scene, "VisualScene");
    IntrusivePointer<TempExportNode> const root(new TempExportNode(nullptr));
    {
        IntrusivePointer<TempExportNode> const group(new TempExportNode(nullptr));
        root->children.push_back(group);
        group->build_children(*model);
    }
    for (auto const& child : root->children) {
        document->visual_scene_library.visual_scenes.back()->nodes.push_back(std::make_unique<collada::Node>());
        convert_export_node(*child.get(), *document->visual_scene_library.visual_scenes.back()->nodes.back());
    }
    document->scene = std::make_unique<InstanceVisualScene>();
    document->scene->url = "#" + document->visual_scene_library.visual_scenes.back()->id;
}
}
