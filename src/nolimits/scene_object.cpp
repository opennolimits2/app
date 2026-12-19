#include "nolimits/scene_object.hpp"

#include "engine/allege.hpp"
#include "engine/error_object.hpp"
#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/job_used_in_scope.hpp"
#include "engine/light.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/moving_object.hpp"
#include "engine/node.hpp"
#include "engine/node_owner.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/ref_object.hpp"
#include "engine/render_moving_object.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_model.hpp"
#include "engine/shader_program.hpp"
#include "engine/shared_resource.hpp"
#include "engine/shared_resource_class.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/string_tools.hpp"
#include "engine/texture_load_options.hpp"
#include "engine/wildcard.hpp"
#include "engine/xml.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_model_flags.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/material_cache.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_arguments.hpp"
#include "nolimits/scene_object_lod.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {

void const* scene_object_interface_identifier() {
    static std::byte identifier{};
    return &identifier;
}
namespace {
constexpr std::uint8_t load_flags_kept_mask = 0xf0;
constexpr std::uint8_t load_flags_default = 0x2;
}

engine::Model* NLSceneObject::archive_model() const {
    if ((data.flags & scene_object_flags::world_entity) != 0) {
        return reference.get();
    }
    if (root_object == nullptr) {
        return nullptr;
    }
    return static_cast<engine::Model*>(static_cast<engine::MovingObject*>(root_object.get())->model.get());
}

NLSceneObject::NLSceneObject(engine::FilePath const& requested_path, Park* owner_park, std::uint8_t requested_load_mode,
                             CoasterStyleSettings const* options, std::uint8_t load_request_flag)
    : park(owner_park), path(requested_path), load_request_flag(load_request_flag), load_mode(requested_load_mode) {
    if (options != nullptr) {
        load_options = std::make_unique<CoasterStyleSettings>(*options);
    }
    if (root_object != nullptr) {
        root_object->set_entity_message_delegate(nullptr, false);
        root_object.reset();
    }
    reference.reset();
    occluders.clear();
    data.reset();
    transform = engine::Matrix4x3rm<float>::identity();
    load_flags = static_cast<std::uint8_t>((load_flags & load_flags_kept_mask) | load_flags_default);
    bounding_box = {};
    origin = {};
    path.text.shrink_to_fit();
}

NLSceneObject::~NLSceneObject() {
    root_object.reset();
    load_options.reset();
}

void const* NLSceneObject::query_interface(void const* identifier) const {
    if (identifier == scene_object_interface_identifier()) {
        return this;
    }
    return engine::BaseObject::query_interface(identifier);
}

std::shared_ptr<NLSceneObject> NLSceneObject::create(engine::FilePath const& path, Park* park, std::int32_t load_mode, CoasterStyleSettings const* options,
                                                     std::uint8_t const* load_request_flag) {
    return std::make_shared<NLSceneObject>(path, park, static_cast<std::uint8_t>(load_mode), options, *load_request_flag);
}

namespace {
constexpr std::uint8_t load_flag_scaled = 0x1;

constexpr std::uint8_t LOAD_FLAG_UNIFORM_SCALE = 0x2;

constexpr std::uint8_t load_flag_initialized = 0x8;

constexpr std::uint8_t request_flag_marker = 0x4;

constexpr std::uint8_t request_flag_second_option = 0x8;

constexpr std::uint8_t load_mode_instanced = 2;

constexpr float BOX_MAPPING_EXTENT = 1.5384616f;

constexpr float MINIMUM_LIGHT_INTENSITY = 0.001f;

void configure_light(SceneObjectLightSource& light, SceneObjectData& data, engine::Light& node_light, engine::Vector3<float> const& position,
                     engine::Vector3<float> direction, engine::Vector3<float> const& up) {
    if (light.is_spot) {
        auto const length_squared = direction.x * direction.x + direction.y * direction.y + direction.z * direction.z;
        if (length_squared < 1.17549435e-38f) {
            direction.x = 0.0f;
            direction.y = 0.0f;
            direction.z = -1.0f;
        }
        node_light.set_spot(position, light.spot_cutoff, light.spot_exponent, light.range, direction, up);
    } else {
        node_light.set_point(position, light.range);
    }
    std::uint32_t color = light.color.channels;
    auto const light_name = engine::trimmed(light.name);
    for (auto& pair : data.user_colors) {
        if (engine::is_blank(pair.light_sources.c_str())) {
            continue;
        }
        auto const pattern = engine::trimmed(pair.light_sources);
        if (engine::wildcard_match(light_name.c_str(), pattern.c_str(), false)) {
            color = pair.default_color.channels;
        }
    }
    node_light.diffuse_color = color;
    node_light.specular_color = 0xff000000;
    auto const intensity = light.intensity;
    node_light.color_scale = intensity > MINIMUM_LIGHT_INTENSITY ? std::fmin(intensity, 1000.0f) : MINIMUM_LIGHT_INTENSITY;
}
}

void NLSceneObject::reset_transform() {
    transform = engine::Matrix4x3rm<float>::identity();
}

void NLSceneObject::apply_transform() {
    transform.translate_locally(data.base_offset.x, data.base_offset.y, data.base_offset.z);
    if ((data.flags & scene_object_flags::use_mesh_origin_as_pivot) != 0) {
        origin = data.base_offset;
    }
    if (data.base_rotation.y != 0.0f) {
        transform.rotate_locally_around_y(engine::radians(data.base_rotation.y));
    }
    if (data.base_rotation.x != 0.0f) {
        transform.rotate_locally_around_x(engine::radians(data.base_rotation.x));
    }
    if (data.base_rotation.z != 0.0f) {
        transform.rotate_locally_around_z(engine::radians(data.base_rotation.z));
    }
    auto const scale = data.base_scale;
    if (scale.x == 1.0f && scale.y == 1.0f && scale.z == 1.0f) {
        load_flags = static_cast<std::uint8_t>(load_flags | load_flag_scaled);
        return;
    }
    auto const uniform = std::fabs(scale.x) == std::fabs(scale.z) && std::fabs(scale.x) == std::fabs(scale.y);
    load_flags = static_cast<std::uint8_t>((load_flags & ~LOAD_FLAG_UNIFORM_SCALE) | (uniform ? LOAD_FLAG_UNIFORM_SCALE : 0));
    for (auto& row : transform.rows) {
        row[0] = scale.x * row[0];
        row[1] = scale.y * row[1];
        row[2] = scale.z * row[2];
    }
    load_flags = static_cast<std::uint8_t>(load_flags | load_flag_scaled);
}

void NLSceneObject::apply_style_settings(engine::JobState& job, engine::Model* model, FinalRenderModelFlags& flags) const {
    PathTable table;
    apply_box_texture_mapping(model, {.scale = {.x = BOX_MAPPING_EXTENT, .y = BOX_MAPPING_EXTENT, .z = BOX_MAPPING_EXTENT}});
    create_final_render_objects_from_model(&job,&table, model,
                                           load_options.get(), &flags, nullptr);
}

void NLSceneObject::load_lod_models(engine::JobState& job, engine::IntrusivePointer<engine::Model>& model, engine::SceneLoadOptions& options,
                                    FinalRenderModelFlags& flags) {
    if (data.lods.empty()) {
        return;
    }
    bool base_single_mesh = false;
    if ((data.flags & scene_object_flags::skinning) != 0) {
        std::string text;
        path.get_text(text);
        engine::log_warning("%s: LODs with skinning not supported. Ignoring all LODs\n", text.c_str());
        return;
    }
    if (!check_unique_lod_names(&data.model_path, model.get(), true, false, &base_single_mesh)) {
        return;
    }
    std::sort(data.lods.begin(), data.lods.end(), SceneObjectLodNearer{});
    std::size_t count;
    if (data.lods.size() > SceneObjectData::MAX_LODS) {
        auto const text = path.text;
        engine::log_warning("%s: Too many LODs, only %zu LODs are supported. The remaining will be ignored.\n", text.c_str(), SceneObjectData::MAX_LODS);
        count = SceneObjectData::MAX_LODS;
    } else if (data.lods.empty()) {
        return;
    } else {
        count = data.lods.size();
    }
    for (std::size_t index = 0; index < count; ++index) {
        auto* const entry = data.lods.data() + index;
        auto loaded = engine::load_scene_model(job, entry->path, data.content_path, &options);
        engine::IntrusivePointer<engine::Model> lod(loaded.release_ownership());
        engine::pump_job_progress(&job, false);
        if (lod.get() == nullptr) {
            std::string text;
            entry->path.get_text(text);
            engine::log_warning("%s: Cannot load file, ignoring LOD.", text.c_str());
            continue;
        }
        if (load_options != nullptr) {
            apply_style_settings(job, lod.get(), flags);
        }
        bool lod_single_mesh;
        if (check_unique_lod_names(&entry->path, lod.get(), false, base_single_mesh, &lod_single_mesh)) {
            data.link_lod_model(entry, lod.get(), model.get(), false, (data.flags & scene_object_flags::LOD_FADING_OUT_DIRECT) != 0,
                                entry->distance, entry->fade_distance_factor);
        }
    }
}

void NLSceneObject::build_lights(engine::JobState& job, engine::IntrusivePointer<engine::Model>& model) {
    for (auto& light : data.light_sources) {
        engine::IntrusivePointer<engine::Node> node;
        engine::Vector3<float> position;
        engine::Vector3<float> direction;
        engine::Vector3<float> up;
        if (!light.from_model) {
            node = engine::create_node();
            auto default_light = engine::make_default_light();
            default_light->directional = true;
            node->set_light(default_light);
            light.node_index = static_cast<std::int32_t>(model->node_count());
            model->add_node(node.get());
            if (!light.parent.empty()) {
                engine::Node* parent = nullptr;
                auto const count = static_cast<std::int32_t>(model->node_count());
                for (std::int32_t index = 0; index < count && parent == nullptr; ++index) {
                    auto* const candidate = model->node_at(index);
                    if (candidate->owner != nullptr && candidate->name == light.parent) {
                        parent = candidate;
                    }
                }
                if (parent != nullptr) {
                    node->assign_parent(parent);
                } else {
                    std::string text;
                    path.get_text(text);
                    engine::add_job_warning_formatted(job, "%s: Ignoring light's parent with name='%s' because there is no mesh node with that name in the model file", text.c_str(), light.parent.c_str());
                }
            }
            node->set_name(light.name);
            direction = light.direction;
            position = light.position;
            up = light.up_vector;
            if (node.get() == nullptr) {
                continue;
            }
        } else {
            engine::Node* found = nullptr;
            if (!light.name.empty()) {
                auto const count = static_cast<std::int32_t>(model->node_count());
                for (std::int32_t index = 0; index < count && found == nullptr; ++index) {
                    auto* const candidate = model->node_at(index);
                    if (candidate->light != nullptr && candidate->name == light.name) {
                        light.node_index = index;
                        found = candidate;
                    }
                }
            }
            if (found == nullptr) {
                engine::add_job_warning_formatted(job, "Ignoring light with name='%s' because it cannot be found in the model file", light.name.c_str());
                continue;
            }
            direction = found->light->direction;
            position = {.x = found->light->position.x, .y = found->light->position.y, .z = found->light->position.z};
            up = found->light->up;
            node = engine::IntrusivePointer<engine::Node>::retained(found);
        }
        configure_light(light, data, *node->light, position, direction, up);
    }
}

void NLSceneObject::create_root_object(engine::JobState& job, engine::IntrusivePointer<engine::Model>& model) {
    auto const flags = data.flags;
    if ((flags & scene_object_flags::world_entity) != 0) {
        reference.reset(model.release_ownership());
        return;
    }
    auto const current_load_flags = load_flags;
    engine::JobUsedInScope const scope(job, data.model_path);
    engine::pump_job_progress(&job, false);
    auto const current_flags = data.flags;
    engine::ShaderFlag shader_flags{};
    if ((flags & (1u << 19)) != 0) {
        shader_flags |= engine::ShaderFlag::instanced;
    }
    if ((current_load_flags & load_flag_scaled) != 0) {
        shader_flags |= engine::ShaderFlag::scaled;
    }
    auto object_flags = engine::GameObjectFlag::parent_message;
    if ((current_flags & (1u << 19)) != 0) {
        object_flags |= engine::GameObjectFlag::ignored_by_wind_scaling;
    }
    if ((current_flags & scene_object_flags::LOD_FADING) != 0) {
        object_flags |= engine::GameObjectFlag::fades_levels_of_detail;
        if ((current_flags & scene_object_flags::LOD_FADING_OUT_DIRECT) != 0) {
            object_flags |= engine::GameObjectFlag::fades_last_level_of_detail;
        }
    }
    if ((current_flags & (1u << 26)) != 0) {
        object_flags |= engine::GameObjectFlag::secondary_octree;
    }
    auto* const instance = new engine::RenderMovingObject(job, &shader_flags, &object_flags, model.get());
    root_object.reset(instance);
    model.reset();
}

bool NLSceneObject::load_scene_object_content(engine::JobState& job, FinalRenderModelFlags& flags, engine::IntrusivePointer<engine::Model>& model) {
    apply_transform();
    if (data.model_path.text.empty()) {
        std::string text;
        path.get_text(text);
        engine::add_job_warning_formatted(job, "%s: Cannot load scene object (Empty model path).", text.c_str());
        return false;
    }
    engine::SceneLoadOptions options;
    auto const object_flags = data.flags;
    options.first = (object_flags & scene_object_flags::world_entity) == 0;
    options.autodesk_assign_smoothing_groups = (object_flags & scene_object_flags::FORCE_3DS_SMOOTHING) != 0;
    options.skinned_model = (object_flags & (scene_object_flags::skinning | scene_object_flags::world_entity)) == scene_object_flags::skinning;
    options.mark_back_sides = true;
    if ((load_request_flag & request_flag_second_option) != 0) {
        options.autodesk_ignore_transforms = true;
        options.first = false;
    }
    if ((load_request_flag & request_flag_double_sided_materials) != 0) {
        options.lightwave_option = true;
        options.mark_back_sides = false;
    }
    auto loaded = engine::load_scene_model(job, data.model_path, data.content_path, &options);
    model = engine::IntrusivePointer<engine::Model>(loaded.release_ownership());
    auto* const loaded_model = model.get();
    if (loaded_model == nullptr) {
        std::string text;
        path.get_text(text);
        engine::add_job_warning_formatted(job, "%s: Cannot load scene object. Check the message console for details.", text.c_str());
        return false;
    }
    engine::pump_job_progress(&job, false);
    if (load_options != nullptr) {
        apply_style_settings(job, loaded_model, flags);
    }
    load_lod_models(job, model, options, flags);
    build_lights(job, model);
    apply_lod_clips(&data.model_path, loaded_model, &data.clips, (data.flags & scene_object_flags::LOD_FADING_OUT_DIRECT) != 0);
    replace_materials(&job, loaded_model, data.files);
    if ((data.flags & scene_object_flags::AUTOPLANT) != 0 && load_mode == load_mode_instanced) {
        if (can_be_instanced(loaded_model)) {
            engine::log_verbose("CanBeInstanced: %s\n", path.text.c_str());
            data.flags |= (1u << 19);
        }
    }
    if ((data.flags & (1u << 20)) != 0) {
        std::int32_t const optimize_flags = 0;
        loaded_model->optimize_meshes(&optimize_flags, &transform);
        loaded_model->clear_node_key_frames();
        reset_transform();
        origin = {};
        load_flags = static_cast<std::uint8_t>(load_flags | LOAD_FLAG_UNIFORM_SCALE);
    }
    loaded_model->compute_bounding_box(&bounding_box, nullptr, 0.0);
    std::int32_t const occluder_value = 6;
    occluders.set_view_mask(occluder_value);
    occluders.build_from_model(loaded_model);
    create_root_object(job, model);
    return loaded_model != nullptr;
}

bool NLSceneObject::initialize(engine::JobState* job) {
    auto& object = *this;
    auto& data = object.data;
    engine::FilePath directory;
    std::string extension;
    engine::IntrusivePointer<engine::Model> model;
    object.bounding_box = {};
    object.path.get_directory(directory);
    object.path.get_extension(extension);
    engine::to_lower(extension);
    if (object.root_object != nullptr) {
        object.root_object->set_entity_message_delegate(nullptr, false);
        object.root_object.reset();
    }
    object.reference.reset();
    object.occluders.clear();
    data.reset();
    reset_transform();
    object.load_flags = static_cast<std::uint8_t>((object.load_flags & 0xf0) | LOAD_FLAG_UNIFORM_SCALE);
    object.bounding_box = {};
    object.origin = {};
    bool describes_scene_object = extension == ".nl2sco";
    if (!describes_scene_object && extension == ".xml") {
        engine::XMLDocumentScope document;
        auto const error = document.document.load_path(object.path);
        if (error == nullptr) {
            auto* const root = document.document.root.get();
            if (root != nullptr && root->name == "root") {
                describes_scene_object = root->find_tag_element("sceneobject") != nullptr;
            }
        }
    }
    bool prepared;
    if (describes_scene_object) {
        auto const allow_skinning = developer_mode() ? true : (object.load_request_flag & 1) != 0;
        prepared = data.load(*job, object.path, allow_skinning);
        data.compact();
    } else {
        data.model_path.assign(object.path);
        object.path.get_directory(data.content_path);
        prepared = true;
    }
    if ((object.load_request_flag & request_flag_marker) != 0) {
        data.flags |= (1u << 26);
    }
    object.origin = {};
    reset_transform();
    object.load_flags = static_cast<std::uint8_t>(object.load_flags | LOAD_FLAG_UNIFORM_SCALE);
    FinalRenderModelFlags flags = {};
    flags.apply_level_of_detail_flags(ModelColorDetail::without_color_map);
    if (!prepared) {
        return false;
    }
    bool loaded;
    {
        engine::JobUsedInScope const scope(*job, object.path);
        loaded = load_scene_object_content(*job, flags, model);
    }
    if (!loaded) {
        return false;
    }
    object.load_flags = static_cast<std::uint8_t>(object.load_flags | load_flag_initialized);
    return true;
}

void NLSceneObject::replace_materials(engine::JobState* job, engine::Model* model, std::map<std::string, engine::FilePath> const& files) const {
    bool const lod_fading = (data.flags & scene_object_flags::LOD_FADING) != 0;
    for (auto const& entry : files) {
        auto const material = model->find_scene_material(entry.first.c_str());
        if (material.get() == nullptr) {
            std::string text;
            path.get_text(text);
            engine::add_job_warning_formatted(*job, "%s: cannot replace material. '%s' not found in model.", text.c_str(), entry.first.c_str());
        }
    }
    auto const count = static_cast<std::int32_t>(model->material_count());
    for (std::int32_t index = 0; index < count; ++index) {
        auto held = model->material_reference(index);
        auto* const material = static_cast<engine::Material*>(held.get());
        auto const found = files.find(material->name);
        if (found == files.end()) {
            continue;
        }
        std::shared_ptr<engine::ShaderProgram> program;
        engine::ScopedSharedResourceKey scoped;
        if (engine::build_resource_key(*job, scoped.key, engine::engine_resource_classes()[0].name.data(), sizeof(lod_fading), &lod_fading, found->second)) {
            program = engine::get_shared_resource_as<engine::ShaderProgram>(scoped.key);
            if (program == nullptr) {
                program = load_shader_program(job, found->second, lod_fading);
                if (program != nullptr) {
                    engine::register_shared_resource(scoped.key, program);
                }
            }
        }
        if (program != nullptr) {
            material->set_shader_program(program);
        }
        engine::pump_job_progress(job, false);
    }
}

namespace {
constexpr std::uint64_t progress_step_count = 0xa;

constexpr std::uint64_t progress_step_created = 9;

constexpr std::uint64_t progress_step_done = 1;
}

float NLSceneObject::random_rotation(float range) {
    return static_cast<float>(engine::radians(engine::random_fraction() * static_cast<double>(range)));
}

engine::IntrusivePointer<SceneObjectInstance> NLSceneObject::create_instance(engine::JobState* job, SceneObjectInstanceArguments const* arguments) {
    ASSERT(instance_count != std::numeric_limits<std::uint32_t>::max());
    instance_count = instance_count + 1;
    auto step = job->begin_progress_step(progress_step_count);
    step.set(progress_step_created, nullptr);
    engine::IntrusivePointer<SceneObjectInstance> reference;
    {
        std::shared_ptr<NLSceneObject> const owner = shared_from_this();
        reference.reset(new SceneObjectInstance(job, &owner));
    }
    auto& data = this->data;
    engine::Vector3<float> rotation = {};
    if ((data.flags & scene_object_flags::RANDOM_ROTATION_X) != 0) {
        rotation.x = random_rotation(data.random_rotation_variation.x);
    }
    if ((data.flags & scene_object_flags::RANDOM_ROTATION_Y) != 0) {
        rotation.y = random_rotation(data.random_rotation_variation.y);
    }
    if ((data.flags & scene_object_flags::RANDOM_ROTATION_Z) != 0) {
        rotation.z = random_rotation(data.random_rotation_variation.z);
    }
    auto const scale = data.random_scale();
    auto* const instance = reference.get();
    auto const previous_flags = instance->flags;
    instance->flags = previous_flags & ~SceneObjectInstanceFlag::placed;
    instance->set_transform(job, &arguments->position, &scale, &rotation);
    if ((data.flags & scene_object_flags::CUSTOM_UNIFORM_SCALE) != 0 && scale.x == scale.y && scale.x == scale.z) {
        instance->set_keep_uniform_scale(true);
    }
    instance->flags = with_flag(instance->flags, SceneObjectInstanceFlag::placed, has_flag(previous_flags, SceneObjectInstanceFlag::placed));
    if ((data.flags & scene_object_flags::world_entity) == 0) {
        auto const animated_flags =
            with_flag(instance->flags, SceneObjectInstanceFlag::animated, (data.flags & scene_object_flags::PLAY_KEYFRAME_LOOP) != 0);
        instance->flags = with_flag(animated_flags, SceneObjectInstanceFlag::random_animation_start,
                                    (data.flags & scene_object_flags::RANDOM_KEYFRAME_START) != 0);
    }
    step.set(progress_step_done, nullptr);
    if (auto* const main = Main::instance(); main != nullptr) {
        main->on_scene_object_instance_added(job);
    }
    return reference;
}

bool NLSceneObject::matches(engine::FilePath const& requested_path, CoasterStyleSettings const* requested_options,
                            std::uint8_t const& requested_flag) const {
    if (requested_path.text != path.text) {
        return false;
    }
    if (requested_flag != load_request_flag) {
        return false;
    }
    if (load_options.get() == requested_options) {
        return true;
    }
    if (requested_options == nullptr || load_options == nullptr) {
        return false;
    }
    return requested_options->equals(*load_options);
}

namespace {
constexpr std::uint32_t instancing_blocked_flags = 0x2;

constexpr std::uint32_t instancing_blocked_script_flag = 0x800000;
}

bool NLSceneObject::can_be_instanced(engine::Model const* model) const {
    auto const& data = this->data;
    if ((data.flags & instancing_blocked_flags) != 0) {
        return false;
    }
    if (data.user_texture_slots.begin() != data.user_texture_slots.end()) {
        return false;
    }
    if (!data.user_colors.empty()) {
        return false;
    }
    if (!data.scripts.scripts.empty()) {
        return false;
    }
    if (!data.scripts.script_files.empty()) {
        return false;
    }
    if ((data.flags & instancing_blocked_script_flag) != 0) {
        return false;
    }
    auto const material_total = static_cast<std::int32_t>(model->material_count());
    for (std::int32_t index = 0; index < material_total; ++index) {
        auto const* const program = model->material_at(index)->shader_program.get();
        if (program == nullptr) {
            continue;
        }
        if (!program->supports_instancing()) {
            return false;
        }
    }
    return true;
}
}
