#include "engine/lightwave/lightwave_scene.hpp"

#include "engine/allege.hpp"
#include "engine/buffered_text_reader.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/job_used_in_scope.hpp"
#include "engine/light.hpp"
#include "engine/lightwave/envelope_lws3.hpp"
#include "engine/lightwave/layer_object_lws3.hpp"
#include "engine/lightwave/lightwave_object_loader.hpp"
#include "engine/lightwave/lightwave_scene_conversion.hpp"
#include "engine/lightwave/node_lws3.hpp"
#include "engine/lightwave/null_object_lws3.hpp"
#include "engine/lightwave/object_lws3.hpp"
#include "engine/log_function.hpp"
#include "engine/matrix.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/model.hpp"
#include "engine/model_loader.hpp"
#include "engine/node.hpp"
#include "engine/node_owner.hpp"
#include "engine/ref_object.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {

namespace {

constexpr std::uint32_t PARENT_INDEX_MASK = 0xfffffff;

}

std::vector<std::unique_ptr<lightwave::Node_LWS3>>* LightwaveScene::parent_candidates(SceneItemType type) {
    switch (type) {
    case SceneItemType::object:
        return &objects;
    case SceneItemType::light:
        return &lights;
    case SceneItemType::camera:
        return &cameras;
    case SceneItemType::bone:
        return &bones;
    default:
        return nullptr;
    }
}

void LightwaveScene::resolve_parents(LightwaveParentMap* parents) {
    for (auto const& entry : *parents) {
        auto* const item = entry.first;
        auto const reference = entry.second;
        auto const type = reference >> 28;
        auto* const candidates = parent_candidates(static_cast<SceneItemType>(type));
        if (candidates == nullptr) {
            log_notice("LWSLoader: Unknown parent type %d\n", static_cast<std::int32_t>(type));
            continue;
        }
        auto const index = reference & PARENT_INDEX_MASK;
        if (static_cast<std::int32_t>(index) >= static_cast<std::int32_t>(candidates->size())) {
            continue;
        }
        auto* const parent = (*candidates)[index].get();
        if (parent == nullptr || parent == item) {
            continue;
        }
        auto* ancestor = parent;
        do {
            ancestor = ancestor->parent;
        } while (ancestor != nullptr && ancestor != item);
        if (ancestor != nullptr) {
            continue;
        }
        item->parent = parent;
    }
}

std::uint32_t LightwaveScene::hexadecimal_step(std::uint32_t accumulated, std::int32_t character) {
    auto const shifted = static_cast<std::uint32_t>(character) + (accumulated << 4);
    auto result = accumulated;
    if (static_cast<std::uint32_t>(character - 0x41) < 6) {
        result = shifted - 0x37;
    }
    if (static_cast<std::uint32_t>(character - 0x61) < 6) {
        result = shifted - 0x57;
    }
    if (static_cast<std::uint32_t>(character - 0x30) < 10) {
        result = shifted - 0x30;
    }
    return result;
}

bool LightwaveScene::outside_integer_range(std::int64_t value) {
    return static_cast<std::uint64_t>(value) + 0x80000000ull >= UINT32_MAX;
}

LightwaveSceneReference LightwaveScene::parse(ModelLoader* loader, JobState* job, File* file) {
    LightwaveSceneReference result;
    BufferedTextReader reader(file);
    if (loader->verbose) {
        loader->file_path.assign(reader.file->path());
    }
    if (!reader.open()) {
        job->add_path_error_formatted(reader.file->path(), "Filed to open LWS2 File");
        return result;
    }
    try {
        std::string line;
        reader.read_line(line);
        if (line != "LWSC") {
            lightwave::throw_file_read_exception(std::string("Unknown header"));
        }
        reader.read_line(line);
        if (line != "3") {
            lightwave::throw_file_read_exception(std::string("Unsupported header version"));
        }
        auto* const scene = new LightwaveScene();
        result.reset(scene);
        scene->parse_commands(&reader);
    } catch (lightwave::LWFileReadException& exception) {
        result.reset();
        job->add_path_error_formatted(reader.file->path(), "%s", exception.what());
    }
    reader.close();
    return result;
}

namespace {
constexpr std::size_t POSITION_ENVELOPE = 0;

constexpr std::size_t ORIENTATION_ENVELOPE = 3;

constexpr std::int32_t MISSING_MESH_INDEX = -1;

struct ObjectLayout {
    std::int32_t layer_count;
    Vector3<float> pivot;
};

struct PlacedNode {
    lightwave::Node_LWS3* source;
    IntrusivePointer<RefObject> node;

    PlacedNode(lightwave::Node_LWS3* source_node, Node* created)
        : source(source_node), node(IntrusivePointer<RefObject>::retained(created)) {}

    PlacedNode(PlacedNode&& other) noexcept = default;
    PlacedNode(PlacedNode const&) = delete;
    PlacedNode& operator=(PlacedNode const&) = delete;
};

struct SceneConversion {
    JobState& job;
    FilePath const& directory;
    float scale;
    bool layer_name_first;
    bool object_option;
    bool mark_back_sides;
    Model* model = nullptr;
    FilePath path;
    ModelLoader loader;
    std::map<std::pair<std::string, std::int32_t>, std::int32_t> mesh_indices;
    std::map<std::string, ObjectLayout> layouts;
    std::vector<PlacedNode> placed;

    void place_camera(lightwave::Node_LWS3* source);
    void place_light(lightwave::Node_LWS3* source);
    std::int32_t merge_object_model(lightwave::Object_LWO2* object, lightwave::LayerObject_LWS3* layer_object, std::int32_t layer);
    std::int32_t load_layer_mesh(lightwave::LayerObject_LWS3* layer_object, std::int32_t layer);
    std::string compose_instance_name(LightwaveScene* scene, lightwave::LayerObject_LWS3* layer_object, std::string const& name,
                                      std::string const& layer_name) const;
    void place_layer_object(LightwaveScene* scene, lightwave::Node_LWS3* source, lightwave::LayerObject_LWS3* layer_object);
    void place_object(LightwaveScene* scene, lightwave::Node_LWS3* source);
};

struct Placement {
    Vector3<float> position;
    Vector3<float> rotation;
};

template <typename Element>
std::uint32_t listed_count(std::vector<Element> const& list) {
    if (static_cast<std::int32_t>(list.size()) < 1) {
        return 0;
    }
    return static_cast<std::uint32_t>(list.size());
}

Placement read_placement(lightwave::Node_LWS3 const* source) {
    Placement placement;
    auto const count = static_cast<std::int32_t>(source->envelopes.size());
    if (count < 3) {
        return placement;
    }
    auto const& envelopes = source->envelopes;
    if (envelopes[POSITION_ENVELOPE]->key_count >= 1 && envelopes[POSITION_ENVELOPE + 1]->key_count >= 1 &&
        envelopes[POSITION_ENVELOPE + 2]->key_count >= 1) {
        placement.position = {.x = envelopes[POSITION_ENVELOPE]->first_key_value(),
                              .y = envelopes[POSITION_ENVELOPE + 1]->first_key_value(),
                              .z = envelopes[POSITION_ENVELOPE + 2]->first_key_value()};
    }
    if (count >= 6 && envelopes[ORIENTATION_ENVELOPE]->key_count >= 1 && envelopes[ORIENTATION_ENVELOPE + 1]->key_count >= 1 &&
        envelopes[ORIENTATION_ENVELOPE + 2]->key_count >= 1) {
        placement.rotation = {.x = envelopes[ORIENTATION_ENVELOPE]->first_key_value(),
                              .y = envelopes[ORIENTATION_ENVELOPE + 1]->first_key_value(),
                              .z = envelopes[ORIENTATION_ENVELOPE + 2]->first_key_value()};
    }
    return placement;
}

void SceneConversion::place_camera(lightwave::Node_LWS3* source) {
    auto const placement = read_placement(source);
    auto const& position = placement.position;
    auto const& rotation = placement.rotation;
    auto node = create_node();
    node->set_name(static_cast<lightwave::Camera_LWS3*>(source)->name);
    auto matrix = Matrix4x3rm<float>::identity();
    matrix.rotate_locally_around_y(-rotation.x);
    matrix.rotate_locally_around_x(-rotation.y);
    matrix.rotate_locally_around_z(rotation.z);
    matrix.rows[0][3] = position.x;
    matrix.rows[1][3] = position.y;
    matrix.rows[2][3] = -position.z;
    auto transform = create_camera_transform();
    *transform = matrix;
    auto moved_transform = std::move(transform);
    node->set_camera_transform(moved_transform);
    model->add_node(node.get());
    placed.emplace_back(source, node.get());
}

void SceneConversion::place_light(lightwave::Node_LWS3* source) {
    auto const placement = read_placement(source);
    Vector3<float> const position = {.x = placement.position.x, .y = placement.position.y, .z = -placement.position.z};
    auto const heading = placement.rotation.x;
    auto const pitch = placement.rotation.y;
    auto* const light_source = static_cast<lightwave::Light_LWS3*>(source);
    PackedColor color;
    color.set_alpha_fraction(1.0f);
    color.set_red_fraction(light_source->color.x);
    color.set_green_fraction(light_source->color.y);
    color.set_blue_fraction(light_source->color.z);
    auto node = create_node();
    auto light = make_default_light();
    node->set_name(light_source->name);
    auto const range = light_source->falloff_type == lightwave::LightFalloffType_LWS3::off ? std::numeric_limits<float>::max() : light_source->range;
    switch (light_source->type) {
    case lightwave::LightType_LWS3::directional:
        light->set_directional(position);
        break;
    case lightwave::LightType_LWS3::point:
        light->set_point(position, range);
        break;
    case lightwave::LightType_LWS3::spot: {
        Vector3<float> direction = {.x = 0.0f, .y = 0.0f, .z = -1.0f};
        Vector3<float> up = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
        Matrix4x3rm<float> matrix;
        matrix.set_rotation_around_y(-heading);
        matrix.rotate_globally_around_x(-pitch);
        direction = normalized(matrix.rotate_vector(direction));
        up = normalized(matrix.rotate_vector(up));
        auto const cone_angle = light_source->cone_angle;
        auto const exponent = spot_exponent(cone_angle, cone_angle - light_source->edge_angle);
        light->set_spot(position, cone_angle, exponent, range, direction, up);
        break;
    }
    default:
        break;
    }
    light->color_scale = light_source->intensity;
    light->set_diffuse_color(color.channels);
    light->set_specular_color(0xff000000);
    auto moved_light = std::move(light);
    node->set_light(moved_light);
    model->add_node(node.get());
    placed.emplace_back(source, node.get());
}

void place_null_object(SceneConversion& conversion, lightwave::NullObject_LWS3* null_object) {
    auto node = create_node();
    node->set_name(null_object->name);
    null_object->convert_motion(node.get());
    conversion.model->add_node(node.get());
    conversion.placed.emplace_back(null_object, node.get());
}

std::int32_t SceneConversion::merge_object_model(lightwave::Object_LWO2* object, lightwave::LayerObject_LWS3* layer_object, std::int32_t layer) {
    auto converted = object->convert(job, directory, layer, 0, object_option, mark_back_sides, scale);
    if (converted.get() == nullptr) {
        return MISSING_MESH_INDEX;
    }
    auto* const loaded = converted.get();
    if (static_cast<std::uint32_t>(loaded->mesh_count()) != 1) {
        return MISSING_MESH_INDEX;
    }
    auto* const mesh = loaded->mesh_at(0);
    auto mesh_node = loaded->node_of_mesh(mesh);
    if (mesh_node.get() == nullptr) {
        Tools::intern_error("scene has no mesh node");
    }
    Vector3<float> const pivot = mesh_node->pivot;
    mesh_node.reset();
    auto const layer_count = object->layer_count;
    layouts.try_emplace(layer_object->name, ObjectLayout{.layer_count = layer_count, .pivot = pivot});
    auto const node_total = static_cast<std::int32_t>(loaded->node_count());
    if (node_total >= 1) {
        for (std::int32_t index = node_total - 1; index >= 0; --index) {
            auto const node = loaded->node_reference(index);
            loaded->remove_node_object(node.get());
        }
    }
    auto* const target = model;
    auto const before = target->mesh_count();
    target->append_model(loaded);
    converted.reset();
    if (static_cast<std::uint32_t>(target->mesh_count()) != static_cast<std::uint32_t>(before) + 1u) {
        Tools::intern_error("invalid mesh count after merge");
    }
    return static_cast<std::int32_t>(before);
}

std::int32_t SceneConversion::load_layer_mesh(lightwave::LayerObject_LWS3* layer_object, std::int32_t layer) {
    path.assign(directory);
    path.append_component(layer_object->name.c_str());
    auto const file = open_file(path);
    auto index = MISSING_MESH_INDEX;
    if (file == nullptr) {
        std::string text;
        path.get_text(text);
        job.add_error_formatted("Object not found: %s\n", text.c_str());
        return index;
    }
    {
        lightwave::LoadOptions const options{};
        auto const object = options.load_object(&job, *file.get());
        if (!object) {
            std::string text;
            file->path().get_text(text);
            job.add_error_formatted("Object not found: %s", text.c_str());
        } else {
            JobUsedInScope const scope(job, path);
            index = merge_object_model(object.get(), layer_object, layer);
        }
    }
    if (index != MISSING_MESH_INDEX) {
        std::pair<std::string, std::int32_t> key{layer_object->name, layer};
        mesh_indices.try_emplace(std::move(key), index);
    }
    return index;
}

void strip_extension(std::string& name) {
    auto size = name.size();
    while (size != 0) {
        auto const character = name[size - 1];
        --size;
        if (character == '.') {
            name.resize(size, '\0');
            break;
        }
    }
}

bool shares_layer_and_name(lightwave::Node_LWS3* candidate, lightwave::LayerObject_LWS3* layer_object) {
    auto* const other = dynamic_cast<lightwave::LayerObject_LWS3*>(candidate);
    if (other == nullptr || other->visibility == 0 || other->layer != layer_object->layer) {
        return false;
    }
    return other->name == layer_object->name;
}

std::string SceneConversion::compose_instance_name(LightwaveScene* scene, lightwave::LayerObject_LWS3* layer_object, std::string const& name,
                                                   std::string const& layer_name) const {
    std::string full_name;
    if (layer_name_first) {
        if (layer_name.empty()) {
            full_name = name;
        } else {
            full_name = layer_name;
            full_name.push_back(':');
            full_name.append(name.data(), name.size());
        }
    } else {
        full_name = name;
        if (!layer_name.empty()) {
            full_name.push_back(':');
            full_name.append(layer_name.data(), layer_name.size());
        }
    }
    std::int32_t duplicate_count = 0;
    std::int32_t last_position = -1;
    auto const object_count = listed_count(scene->objects);
    for (std::uint64_t index = 0; index != object_count; ++index) {
        auto* const candidate = scene->objects[index].get();
        if (candidate == nullptr || !shares_layer_and_name(candidate, layer_object)) {
            continue;
        }
        if (candidate == layer_object) {
            last_position = duplicate_count;
        }
        ++duplicate_count;
    }
    if (duplicate_count >= 2) {
        std::array<char, 0x32> suffix;
        std::snprintf(suffix.data(), suffix.size(), " (%d)", last_position + 1);
        full_name.append(suffix.data());
    }
    return full_name;
}

void SceneConversion::place_layer_object(LightwaveScene* scene, lightwave::Node_LWS3* source, lightwave::LayerObject_LWS3* layer_object) {
    auto const layer = layer_object->layer;
    auto mesh_index = MISSING_MESH_INDEX;
    {
        std::pair<std::string, std::int32_t> const key{layer_object->name, layer};
        auto const found = mesh_indices.find(key);
        if (found != mesh_indices.end()) {
            mesh_index = found->second;
        }
    }
    if (mesh_index == MISSING_MESH_INDEX) {
        mesh_index = load_layer_mesh(layer_object, layer);
    }
    if (mesh_index == MISSING_MESH_INDEX) {
        return;
    }
    auto mesh_reference = model->mesh_reference(mesh_index);
    auto node = create_node();
    {
        auto owner = create_node_owner();
        owner->set_mesh(mesh_reference.get());
        auto moved_owner = std::move(owner);
        node->set_owner(moved_owner);
    }
    auto name = layer_object->name;
    strip_extension(name);
    Vector3<float> pivot;
    std::string layer_name;
    auto const layout = layouts.find(layer_object->name);
    if (layout != layouts.end()) {
        pivot = layout->second.pivot;
        if (layout->second.layer_count >= 2) {
            layer_name = trimmed(mesh_reference->name);
            if (layer_name.empty()) {
                format_text(layer_name, "Layer%d", layer);
            }
        }
    }
    auto const full_name = compose_instance_name(scene, layer_object, name, layer_name);
    node->set_name(full_name);
    node->set_pivot(pivot);
    source->convert_motion(node.get());
    model->add_node(node.get());
    placed.emplace_back(source, node.get());
}

void SceneConversion::place_object(LightwaveScene* scene, lightwave::Node_LWS3* source) {
    auto* const object = static_cast<lightwave::Object_LWS3*>(source);
    auto* const null_object = object->as_null_object();
    auto* const layer_object = object->as_layer_object();
    if (layer_object != nullptr) {
        if (layer_object->visibility == 0) {
            return;
        }
        place_layer_object(scene, source, layer_object);
        return;
    }
    if (null_object == nullptr) {
        return;
    }
    place_null_object(*this, null_object);
}

void link_parents(std::vector<PlacedNode> const& placed) {
    for (auto const& entry : placed) {
        auto* const parent = entry.source->parent;
        if (parent == nullptr) {
            continue;
        }
        for (auto const& candidate : placed) {
            if (candidate.source == parent) {
                static_cast<Node*>(entry.node.get())->assign_parent(static_cast<Node*>(candidate.node.get()));
                break;
            }
        }
    }
}
}

IntrusivePointer<Model> LightwaveScene::convert(JobState& job, FilePath const& directory, std::uint8_t, bool layer_name_first, bool object_option, bool mark_back_sides,
                                                float scale) {
    SceneConversion conversion = {.job = job,
                                  .directory = directory,
                                  .scale = scale,
                                  .layer_name_first = layer_name_first,
                                  .object_option = object_option,
                                  .mark_back_sides = mark_back_sides};
    auto* const model = new Model();
    IntrusivePointer<Model> result{model};
    conversion.model = model;
    model->source_path.assign(directory);
    model->frame_rate = static_cast<double>(frames_per_second);
    PackedColor ambient;
    ambient.set_red_fraction(ambient_color.x * ambient_intensity);
    ambient.set_green_fraction(ambient_color.y * ambient_intensity);
    ambient.set_blue_fraction(ambient_color.z * ambient_intensity);
    ambient.set_alpha_fraction(1.0f);
    model->ambient_color = ambient.channels;
    auto const camera_count = listed_count(cameras);
    for (std::uint64_t index = 0; index != camera_count; ++index) {
        conversion.place_camera(cameras[index].get());
    }
    auto const light_count = listed_count(lights);
    for (std::uint64_t index = 0; index != light_count; ++index) {
        conversion.place_light(lights[index].get());
    }
    auto const object_count = listed_count(objects);
    for (std::uint64_t index = 0; index != object_count; ++index) {
        conversion.place_object(this, objects[index].get());
    }
    link_parents(conversion.placed);
    model->build_key_caches();
    model->remove_unused_materials();
    return result;
}
}
