#include "nolimits/scene_object_instance.hpp"

#include "engine/allege.hpp"
#include "engine/border_cookie_clip_texture_extra_data.hpp"
#include "engine/color.hpp"
#include "engine/engine.hpp"
#include "engine/entity.hpp"
#include "engine/entity_message.hpp"
#include "engine/entity_message_get_entity_tex.hpp"
#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "engine/game_object_message.hpp"
#include "engine/job_state.hpp"
#include "engine/lazy_texture.hpp"
#include "engine/light.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/moving_mesh_object.hpp"
#include "engine/moving_object.hpp"
#include "engine/node.hpp"
#include "engine/node_runtime_cache_node.hpp"
#include "engine/object_angle_states.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/program_environment.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/ref_object.hpp"
#include "engine/render_moving_object.hpp"
#include "engine/render_object.hpp"
#include "engine/render_targets.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/texture_request.hpp"
#include "engine/tick_entity_data.hpp"
#include "engine/vector.hpp"
#include "engine/wildcard.hpp"
#include "nolimits/axis_angle.hpp"
#include "nolimits/edit_object_bounds_message.hpp"
#include "nolimits/edit_object_draw_object.hpp"
#include "nolimits/edit_object_pick_object_message.hpp"
#include "nolimits/edit_object_visible_indices_message.hpp"
#include "nolimits/entity_name_paths.hpp"
#include "nolimits/get_description_entity_message.hpp"
#include "nolimits/lua/engine_access.hpp"
#include "nolimits/main.hpp"
#include "nolimits/nativemethods/native_methods.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/rendered_park.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_data.hpp"
#include "nolimits/scene_object_element_transform.hpp"
#include "nolimits/scene_object_instance_bone.hpp"
#include "nolimits/scene_object_instance_containers.hpp"
#include "nolimits/scene_object_instance_control.hpp"
#include "nolimits/scene_object_instance_effect.hpp"
#include "nolimits/scene_object_instance_element_state.hpp"
#include "nolimits/scene_object_instance_script_parameters.hpp"
#include "nolimits/scene_object_instance_update.hpp"
#include "nolimits/scene_object_light_source.hpp"
#include "nolimits/scene_object_memento.hpp"
#include "nolimits/script_collection.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/transform_frame.hpp"
#include "nolimits/warning_flag_scope.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <typeinfo>
#include <utility>
#include <vector>

namespace nolimits {

std::vector<SceneObjectInstance*>& pending_scene_object_instances() {
    static std::vector<SceneObjectInstance*> instances;
    return instances;
}

engine::SpinLock& pending_scene_object_instances_lock() {
    static engine::SpinLock lock;
    return lock;
}
namespace {
constexpr std::uint32_t visible_render_flag = 4;
}

bool SceneObjectInstance::pick_available(std::uint64_t) const {
    return true;
}

void SceneObjectInstance::set_pick_selected(bool selected, std::uint64_t) {
    flags = with_flag(flags, SceneObjectInstanceFlag::selected, selected);
}

bool SceneObjectInstance::pick_selected(std::uint64_t) const {
    return has_flag(flags, SceneObjectInstanceFlag::selected);
}

std::uint64_t SceneObjectInstance::pick_count() const {
    return 1;
}

bool SceneObjectInstance::pick_locked() const {
    return has_flag(flags, SceneObjectInstanceFlag::locked);
}

engine::Vector3<float> SceneObjectInstance::pick_position(std::uint64_t) const {
    return translation;
}

SceneObjectInstance* SceneObjectInstance::as_scene_object_instance() {
    return this;
}

void SceneObjectInstance::set_locked(bool locked) {
    flags = with_flag(flags, SceneObjectInstanceFlag::locked, locked);
}

void SceneObjectInstance::set_keep_uniform_scale(bool keep_uniform_scale) {
    flags = with_flag(flags, SceneObjectInstanceFlag::keep_uniform_scale, keep_uniform_scale);
}

void SceneObjectInstance::set_hidden(bool hidden) {
    auto const previous_flags = flags;
    if (has_flag(previous_flags, SceneObjectInstanceFlag::hidden) == hidden) {
        return;
    }
    flags = with_flag(previous_flags, SceneObjectInstanceFlag::hidden, hidden);
    render_flags = (render_flags & ~visible_render_flag) | (hidden ? 0 : visible_render_flag);
    if (has_moving_object == 0 && !has_flag(previous_flags, SceneObjectInstanceFlag::scene_entity)) {
        return;
    }
    if (game_object == nullptr) {
        return;
    }
    game_object->set_render_layers(render_flags);
}

void SceneObjectInstance::remove_from_scene() {
    auto const state = flags;
    if (!has_flag(state, SceneObjectInstanceFlag::in_scene)) {
        return;
    }
    flags = state & ~SceneObjectInstanceFlag::in_scene;
    if (auto* const root = game_object.get()) {
        scene_object->occluders.unregister_object(root);
        root->remove_from_octree();
    }
    for (std::size_t index = 0; index != lights.size(); ++index) {
        engine::remove_light(lights[index].light.get());
    }
    if (auto* const scripts = this->scripts.get()) {
        for (auto& entry : scripts->entries) {
            entry.effect->set_enabled(false);
        }
    }
}

void SceneObjectInstance::add_to_scene() {
    auto const state = flags;
    if (has_flag(state, SceneObjectInstanceFlag::in_scene)) {
        return;
    }
    flags = state | SceneObjectInstanceFlag::in_scene;
    for (std::size_t index = 0; index != lights.size(); ++index) {
        engine::add_light(lights[index].light.get());
    }
    if (auto* const root = game_object.get()) {
        root->add_to_octree();
        scene_object->occluders.register_object(root);
    }
    if (auto* const scripts = this->scripts.get()) {
        for (auto& entry : scripts->entries) {
            entry.effect->set_enabled(true);
        }
    }
}

void queue_scene_object_instance_update(SceneObjectInstance* instance) {
    auto& lock = pending_scene_object_instances_lock();
    lock.lock();
    pending_scene_object_instances().push_back(instance);
    lock.unlock();
}

void update_pending_scene_object_instances(bool hierarchy_in_workers, bool use_all_threads) {
    auto& instances = pending_scene_object_instances();
    if (instances.begin() == instances.end()) {
        return;
    }
    engine::ParallelOptions const options = {.thread_count = use_all_threads ? engine::engine_thread_count : 1, .priority = engine::parallel_priority()};
    std::sort(instances.begin(), instances.end(), [](SceneObjectInstance* const& left, SceneObjectInstance* const& right) {
        return left->update_cost > right->update_cost;
    });
    auto const body = [hierarchy_in_workers](std::int32_t begin, std::int32_t end) {
        auto const bucket = engine::parallel_thread_index();
        for (auto index = begin; index < end; ++index) {
            auto const start = static_cast<std::uint32_t>(engine::System::profiling_clock_nanoseconds());
            auto* const instance = pending_scene_object_instances()[static_cast<std::size_t>(index)];
            instance->refresh(true);
            instance->update_queued = false;
            if (hierarchy_in_workers && instance->hierarchy_changed && instance->has_moving_object && instance->game_object != nullptr) {
                instance->hierarchy_changed = false;
                instance->game_object->update_hierarchy(true, true, bucket);
            }
            auto const elapsed = static_cast<std::uint32_t>(engine::System::profiling_clock_nanoseconds()) - start;
            instance->update_cost = elapsed + (instance->update_cost >> 2);
        }
    };
    options.parallel_for_chunked(0, static_cast<std::int32_t>(instances.size()), 1, body);
    if (!hierarchy_in_workers) {
        for (auto position = instances.end(); position != instances.begin();) {
            auto* const instance = *--position;
            if (instance->hierarchy_changed && instance->has_moving_object && instance->game_object != nullptr) {
                instance->hierarchy_changed = false;
                instance->game_object->update_hierarchy(true, false, 0);
            }
        }
    }
    instances.clear();
}

namespace {
constexpr std::int32_t MAXIMUM_OBJECT_VIEW_COUNT = 0xff;

constexpr float MINIMUM_TOP_VIEW_ANGLE = 3.0f;

constexpr std::uint8_t loadable_flag = 0x8;

constexpr auto initial_flags = SceneObjectInstanceFlag::transform_dirty | SceneObjectInstanceFlag::uniform_scale | SceneObjectInstanceFlag::placed;

constexpr auto unloaded_flags = initial_flags | SceneObjectInstanceFlag::constructed;

constexpr std::uint32_t initial_render_flags = 6;

constexpr engine::TextureFlag cookie_texture_flags = engine::TextureFlag::coordinate_bounds | engine::TextureFlag::srgb_scaling | engine::TextureFlag::srgb |
                                                     engine::TextureFlag::fill_border_color | engine::TextureFlag::no_compress | engine::clamped_texture_flags |
                                                     engine::TextureFlag::trilinear_filter | engine::TextureFlag::mipmaps;

struct FieldsGuard {
    SceneObjectInstance* instance;
    bool armed = true;

    ~FieldsGuard() {
        if (!armed) {
            return;
        }
        instance->scripts.reset();
        instance->user_texture_slots.reset();
        instance->bones = {};
        instance->elements = {};
        instance->node_cache.reset();
        instance->bone_states = {};
        instance->element_states = {};
        instance->lights = {};
        instance->scene_object.reset();
        instance->game_object.reset();
    }
};

engine::Vector3<float> to_instance_direction(engine::Matrix4x3rm<float> const& matrix, engine::Vector3<float> const& direction) {
    return engine::normalized(matrix.rotate_vector(direction));
}

engine::Matrix4x3rm<float> const& object_matrix(engine::MovingObject* clone, engine::GameObject* scene_entity) {
    if (clone != nullptr) {
        return clone->local_frame;
    }
    return scene_entity->world;
}
}

SceneObjectInstance::SceneObjectInstance(engine::JobState* job, std::shared_ptr<NLSceneObject> const* owner) : scene_object(*owner) {
    render_flags = initial_render_flags;
    user_colors.fill(UINT32_MAX);
    flags = initial_flags;
    if ((scene_object->load_flags & loadable_flag) == 0) {
        flags = unloaded_flags;
        return;
    }
    FieldsGuard fields{.instance = this};
    engine::IntrusivePointer<engine::RefObject> scene_entity;
    engine::IntrusivePointer<engine::RefObject> clone;
    if ((scene_object->data.flags & scene_object_flags::world_entity) == 0) {
        clone = static_cast<engine::RenderMovingObject*>(scene_object->root_object.get())->clone();
        auto* const created = static_cast<engine::GameObject*>(clone.get());
        if (created != game_object.get()) {
            game_object = engine::IntrusivePointer<engine::GameObject>::retained(created);
        }
        has_moving_object = 1;
    } else {
        auto* const created = new engine::RenderObject(engine::GameObjectFlag::parent_message);
        auto* const model_entity = static_cast<engine::RefObject*>(created);
        if (static_cast<engine::GameObject*>(model_entity) != game_object.get()) {
            game_object = engine::IntrusivePointer<engine::GameObject>::retained(static_cast<engine::GameObject*>(model_entity));
        }
        flags |= SceneObjectInstanceFlag::scene_entity;
        scene_entity.reset(model_entity);
    }
    set_requested_render_layers(game_object.get(), render_flags, this);
    engine::Model* scene;
    if (has_moving_object != 0 && game_object != nullptr) {
        scene = static_cast<engine::MovingObject*>(game_object.get())->model.get();
    } else {
        scene = scene_object->reference.get();
    }
    ASSERT(scene != nullptr);
    auto* const clone_object = static_cast<engine::MovingMeshObject*>(clone.get());
    {
        std::vector<engine::IntrusivePointer<engine::RefObject>> references;
        if (clone_object != nullptr) {
            auto const child_count = static_cast<std::uint32_t>(clone_object->children.size());
            if (static_cast<std::int32_t>(child_count) >= 1) {
                for (std::uint32_t index = 0; index != child_count; ++index) {
                    auto* const child = clone_object->children[index].get();
                    if (child == nullptr) {
                        continue;
                    }
                    auto* const mesh_child = dynamic_cast<engine::MovingMeshObject*>(child);
                    if (mesh_child == nullptr) {
                        continue;
                    }
                    if (mesh_child->mesh_node == nullptr) {
                        continue;
                    }
                    auto* const mesh_reference = static_cast<engine::RefObject*>(mesh_child);
                    references.emplace_back(engine::IntrusivePointer<engine::RefObject>::retained(mesh_reference));
                }
            }
            if (references.empty() && clone_object->mesh_node != nullptr) {
                auto self = engine::IntrusivePointer<engine::RefObject>::retained(static_cast<engine::RefObject*>(clone_object));
                references.emplace_back(std::move(self));
            }
        }
        auto const reference_count = references.size();
        if (elements.size() != reference_count) {
            elements = std::vector<engine::IntrusivePointer<engine::RefObject>>(reference_count);
        }
        std::swap_ranges(references.begin(), references.end(), elements.begin());
    }
    if (clone_object != nullptr && !elements.empty()) {
        std::vector<SceneObjectInstanceBone> bone_vector;
        for (std::size_t element_index = 0; element_index != elements.size(); ++element_index) {
            auto* const element = static_cast<engine::MovingMeshObject*>(elements[element_index].get());
            auto* const mesh = element->collision_geometry.get();
            if (mesh == nullptr) {
                continue;
            }
            auto const part_count = mesh->part_count;
            if (static_cast<std::int64_t>(element->bone_matrices.size()) != static_cast<std::int64_t>(part_count)) {
                continue;
            }
            if (part_count < 1) {
                continue;
            }
            std::int32_t part_index = 0;
            do {
                auto* const bone_node = mesh->parts[part_index].bone_node;
                if (bone_node != nullptr) {
                    auto* const owner_object = elements[element_index].get();
                    bone_vector.emplace_back(owner_object, bone_node, part_index);
                }
                ++part_index;
            } while (part_index < part_count);
        }
        if (bones.size() != bone_vector.size()) {
            bones = std::vector<SceneObjectInstanceBone>(bone_vector.size());
        }
        std::swap_ranges(bone_vector.begin(), bone_vector.end(), bones.begin());
    }
    {
        std::vector<SceneObjectInstanceLight> light_vector;
        auto const& light_sources = scene_object->data.light_sources;
        light_vector.reserve(light_sources.size());
        for (auto const& source : light_sources) {
            auto const node_index = source.node_index;
            if (node_index == -1) {
                continue;
            }
            ASSERT(node_index >= 0 && node_index < static_cast<std::int32_t>(scene->node_count()));
            auto node_reference = scene->node_reference(source.node_index);
            auto* const light_data = node_reference->light.get();
            ASSERT(light_data != nullptr);
            auto* const light = new engine::LightEntity(light_data);
            engine::IntrusivePointer<engine::LightEntity> light_owner(light);
            light->without_state_bit = source.effects_only;
            auto const halo_visible = source.halo_intensity > 0.0f && source.halo_visible;
            light->halo_enabled = halo_visible && source.halo_size > 0.0f;
            light->halo_fade_factor = 4.0f;
            light->halo_toggle_rate = 16.0f;
            light->sample_radius = source.sample_radius;
            light->camera_pull_distance = source.halo_z_offset;
            light->halo_size = source.halo_size;
            light->halo_alpha_factor = source.halo_intensity;
            light->set_casts_shadows(light_data->type == engine::LightType::spot && source.has_shadow);
            auto volume_intensity = source.volume_intensity;
            auto const has_volume = static_cast<std::uint8_t>(source.has_volume);
            if (has_volume != 0 && volume_intensity > 0.0f && volume_intensity < 1.0f) {
                volume_intensity = std::pow(volume_intensity, 0.45454544f);
            }
            light->volume_enabled = has_volume;
            light->volume_range = source.volume_range;
            light->volume_intensity = volume_intensity;
            light->volume_size = source.volume_size;
            auto const has_cookie = !source.cookie_texture_path.text.empty();
            if ((light->casts_shadows || has_volume != 0 || has_cookie) && light->cone_angle_degrees > 0.0f &&
                light->cone_angle_degrees <= 89.0f && light->cone >= 0.0f && light->cone <= 128.0f &&
                has_cookie) {
                WarningFlagScope const warning_scope(job->content().errors_as_warnings);
                auto texture_flags = cookie_texture_flags;
                light->cookie_texture = engine::load_texture(*job, source.cookie_texture_path, engine::PixelFormat::rgbx8, &texture_flags, nullptr);
                if (light->cookie_texture == nullptr) {
                    light->set_casts_shadows(false);
                    light->volume_enabled = false;
                    light->volume_range = 1.0f;
                    light->volume_intensity = 1.0f;
                    light->volume_size = 0.0f;
                } else {
                    auto* const texture = light->cookie_texture.get();
                    for (auto const& extra : texture->extra_data) {
                        auto* const cookie = dynamic_cast<engine::BorderCookieClipTextureExtraData*>(extra.get());
                        if (cookie != nullptr) {
                            light->cookie_clip_up_minimum = cookie->bounds.x;
                            light->cookie_clip_up_maximum = cookie->bounds.y;
                            light->cookie_clip_side_minimum = cookie->bounds.z;
                            light->cookie_clip_side_maximum = cookie->bounds.w;
                            break;
                        }
                    }
                }
            }
            auto& entry = light_vector.emplace_back();
            engine::NodeCache* cache;
            if (clone_object != nullptr) {
                cache = clone_object->root_node_cache();
            } else {
                cache = node_cache.get();
                if (cache == nullptr) {
                    node_cache = std::make_unique<engine::NodeCache>();
                    cache = node_cache.get();
                }
            }
            entry.cache_node = cache->acquire(node_reference.get());
            entry.light = light_owner;
            entry.node_index = source.node_index;
            entry.cache_node->update(0.0);
            engine::Matrix4x3rm<float> inverse;
            entry.cache_node->world.invert_affine_into(inverse);
            engine::Vector3<float> const light_position = {.x = light_data->position.x, .y = light_data->position.y, .z = light_data->position.z};
            engine::transform_point_matrix4x3rm_dispatched(inverse, light_position, entry.position);
            entry.direction = to_instance_direction(inverse, light_data->direction);
            engine::Vector3<float> up = light_data->up;
            if (up.x == 0.0f && up.y == 0.0f && up.z == 0.0f) {
                engine::perpendicular(light_data->direction, false, up);
            }
            entry.up = to_instance_direction(inverse, up);
            entry.initial_position = entry.position;
            entry.initial_direction = entry.direction;
            entry.initial_up = entry.up;
            auto world = object_matrix(clone_object, static_cast<engine::GameObject*>(scene_entity.get()));
            world *= entry.cache_node->world;
            engine::Vector3<float> world_position;
            engine::transform_point_matrix4x3rm_dispatched(world, entry.position, world_position);
            auto const world_direction = to_instance_direction(world, entry.direction);
            auto const world_up = to_instance_direction(world, entry.up);
            light->direction = world_position;
            light->direction_w = 1.0f;
            light->size = world_direction;
            light->up = world_up;
            light->refresh_bounds();
        }
        if (lights.size() != light_vector.size()) {
            lights = std::vector<SceneObjectInstanceLight>(light_vector.size());
        }
        std::swap_ranges(light_vector.begin(), light_vector.end(), lights.begin());
        finish_script_parameters();
        if (clone_object != nullptr) {
            if (auto* const top_view = (*owner)->data.top_view.get(); top_view != nullptr) {
                auto& holder = clone_object->angle_states;
                holder.reset();
                holder = std::make_unique<engine::ObjectAngleStates>();
                auto* const states = holder.get();
                states->settings.has_top_view = top_view->enabled;
                auto clamped = top_view->view_count < MAXIMUM_OBJECT_VIEW_COUNT ? top_view->view_count : MAXIMUM_OBJECT_VIEW_COUNT;
                clamped = clamped > 1 ? clamped : 1;
                auto const count = static_cast<float>(clamped);
                states->settings.view_count = count;
                states->settings.step_fraction = 1.0f / count;
                auto const elevation = top_view->angle_limit > MINIMUM_TOP_VIEW_ANGLE ? std::fmin(top_view->angle_limit, 87.0f) : MINIMUM_TOP_VIEW_ANGLE;
                states->settings.top_view_elevation = static_cast<float>(engine::radians(static_cast<double>(elevation)));
            }
        }
    }
    flags |= SceneObjectInstanceFlag::constructed;
    fields.armed = false;
}

bool SceneObjectInstance::answer_user_defined_message(engine::GameObject* sender, void* message) {
    auto const* const identifier = static_cast<engine::EntityMessage const*>(message)->identifier;
    if (identifier == edit_object_pick_object_identifier()) {
        static_cast<EditObjectPickObjectMessage*>(message)->pick_object = this;
        return true;
    }
    if (identifier != GetDescriptionEntityMessage::message_identifier()) {
        return false;
    }
    auto* const description_message = static_cast<GetDescriptionEntityMessage*>(message);
    auto& description = description_message->description;
    description = "scene object instance";
    if (sender == nullptr) {
        return true;
    }
    description_message->sender_entity_id = sender->entity_id;
    description += ", ";
    description += typeid(*sender).name();
    auto* const moving_object = dynamic_cast<engine::MovingObject*>(sender);
    if (moving_object == nullptr) {
        return true;
    }
    if (moving_object == game_object.get()) {
        description += ", thisobj";
    }
    description += ", elements ";
    description += std::to_string(elements.size());
    for (std::size_t index = 0; index < elements.size(); ++index) {
        if (elements[index].get() == moving_object) {
            description += ", subobject ";
            description += std::to_string(index);
            return true;
        }
    }
    return true;
}

bool SceneObjectInstance::handle_message(void* message) {
    switch (static_cast<engine::EntityMessage const*>(message)->type) {
    case engine::GameObjectMessageType::texture:
        return apply_texture_message(message);
    case engine::GameObjectMessageType::object_scale:
        static_cast<engine::EntityMessageGetObjectScale*>(message)->scale = scripted ? script_scale : scale;
        return true;
    case engine::GameObjectMessageType::object_rotation:
        static_cast<engine::EntityMessageGetObjectRotation*>(message)->rotation = scripted ? script_rotation.y : rotation.y;
        return true;
    case engine::GameObjectMessageType::user_defined:
        return answer_user_defined_message(nullptr, message);
    default:
        return Entity::handle_message(message);
    }
}

bool SceneObjectInstance::on_entity_message(engine::GameObject* sender, void* message) {
    switch (static_cast<engine::EntityMessage const*>(message)->type) {
    case engine::GameObjectMessageType::texture:
        return apply_texture_message(message);
    case engine::GameObjectMessageType::object_scale:
        static_cast<engine::EntityMessageGetObjectScale*>(message)->scale = scripted ? script_scale : scale;
        return true;
    case engine::GameObjectMessageType::object_rotation:
        static_cast<engine::EntityMessageGetObjectRotation*>(message)->rotation = scripted ? script_rotation.y : rotation.y;
        return true;
    case engine::GameObjectMessageType::user_defined:
        return answer_user_defined_message(sender, message);
    default:
        return Entity::handle_message(message);
    }
}

void SceneObjectInstance::remove_pending_scene_object_instance() {
    auto& lock = pending_scene_object_instances_lock();
    lock.lock();
    auto& instances = pending_scene_object_instances();
    auto* position = instances.data();
    auto* const end = position + instances.size();
    while (position != end && *position != this) {
        ++position;
    }
    if (position != end) {
        *position = *(end - 1);
        instances.pop_back();
    }
    lock.unlock();
}

void SceneObjectInstance::destroy() {
    elements = {};
    bones = {};
    if (has_flag(flags, SceneObjectInstanceFlag::constructed)) {
        remove_from_scene();
        if (game_object != nullptr) {
            set_requested_render_layers(game_object.get(), 0, nullptr);
            game_object.reset();
        }
        has_moving_object = 0;
        flags &= ~(SceneObjectInstanceFlag::constructed | SceneObjectInstanceFlag::scene_entity);
    }
    lights = {};
    node_cache.reset();
    if (scripts != nullptr && !scripts->script_states.empty()) {
        engine::log_warning("NLSceneObjectInstance::destroy: script states left!\n");
    }
}

SceneObjectInstance::~SceneObjectInstance() {
    ASSERT(!has_flag(flags, SceneObjectInstanceFlag::in_scene));
    if (update_queued) {
        update_queued = false;
        remove_pending_scene_object_instance();
    }
    destroy();
    ASSERT(scene_object->instance_count != 0);
    scene_object->instance_count = scene_object->instance_count - 1;
    scripts.reset();
    user_texture_slots.reset();
    node_cache.reset();
    scene_object.reset();
}

void const* SceneObjectInstance::query_interface(void const* identifier) const {
    if (identifier == scene_object_interface()) {
        return this;
    }
    return PickObject::query_interface(identifier);
}

namespace {
constexpr std::uint32_t CUSTOM_PARAMETER_COUNT = 16;
}

engine::Node* SceneObjectInstance::mesh_node_at(std::size_t index) {
    if (elements.size() <= index) {
        return nullptr;
    }
    auto* const object = elements[index].get();
    if (object == nullptr) {
        return nullptr;
    }
    return static_cast<engine::MovingMeshObject*>(object)->mesh_node.get();
}

SceneObjectInstanceElementState& SceneObjectInstance::element_state_at(std::size_t index) {
    if (element_states.size() <= index) {
        element_states.resize(elements.size());
    }
    return element_states[index];
}

void SceneObjectInstance::set_element_video_stream(std::int32_t element, std::uint32_t stream_index, std::uint32_t texture) {
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(element));
    auto const element_count = elements.size();
    if (element_count <= index) {
        return;
    }
    auto* const object = static_cast<engine::GameObject*>(elements[index].get());
    if (object == nullptr) {
        return;
    }
    if (element_states.size() <= index) {
        element_states.resize(element_count);
    }
    auto& state = element_states[index];
    if (!state.slot_parameters_changed) {
        for (std::uint32_t slot = 0; slot != state.slot_parameters.size(); ++slot) {
            state.slot_parameters[slot] = object->slot_parameter(slot);
        }
        state.slot_parameters_changed = true;
    }
    object->set_slot_parameter(stream_index, texture);
}

void SceneObjectInstance::set_entity_video_stream(std::uint32_t stream_index, std::uint32_t texture) {
    auto const count = static_cast<std::int32_t>(elements.size());
    for (std::int32_t index = 0; index < count; ++index) {
        set_element_video_stream(index, stream_index, texture);
    }
}

std::int32_t SceneObjectInstance::element_index(char const* name) const {
    if (elements.empty()) {
        return -1;
    }
    for (std::size_t index = 0; index != elements.size(); ++index) {
        auto const* const object = static_cast<engine::MovingMeshObject const*>(elements[index].get());
        if (object->mesh_node->name == name) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

void SceneObjectInstance::set_scene_object_element_rotation(std::int32_t element, AxisAngle const& rotation) {
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(element));
    if (elements.size() <= index || elements[index].get() == nullptr) {
        return;
    }
    auto* const node = mesh_node_at(index);
    if (node == nullptr) {
        return;
    }
    apply_script_rotation(element_state_at(index), node, rotation);
}

void SceneObjectInstance::set_scene_object_bone_rotation(std::int32_t bone, AxisAngle const& rotation) {
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(bone));
    if (bones.size() <= index) {
        return;
    }
    auto* const node = bones[index].bone_node.get();
    if (node == nullptr) {
        return;
    }
    if (bone_states.size() <= index) {
        bone_states.resize(bones.size());
    }
    apply_script_rotation(bone_states[index], node, rotation);
}

std::int32_t SceneObjectInstance::bone_index(std::string const& name) const {
    if (bones.empty()) {
        return -1;
    }
    std::int32_t index = 0;
    for (auto const* bone = bones.data(); bone != bones.data() + bones.size(); ++bone) {
        auto const* const object = static_cast<engine::GameObject const*>(bone->mesh_object.get());
        auto const* const mesh = object->collision_geometry.get();
        auto const* const parts = mesh->part_count == 0 ? nullptr : mesh->parts.data();
        if (parts[bone->part_index].name == name) {
            return index;
        }
        ++index;
    }
    return -1;
}

void SceneObjectInstance::set_scene_object_elements_visible(bool visible) {
    set_elements_visible(visible);
}

void SceneObjectInstance::set_scene_object_key_frame_animation_time(double time) {
    if (std::isnan(time) || has_moving_object == 0) {
        return;
    }
    auto* const scene_object = this->scene_object.get();
    if ((scene_object->data.flags & scene_object_flags::world_entity) != 0) {
        if (scene_object->reference.get() == nullptr) {
            return;
        }
    } else {
        auto* const root = static_cast<engine::MovingObject*>(scene_object->root_object.get());
        if (root == nullptr || root->model == nullptr) {
            return;
        }
    }
    auto const limited = maximum_animation_time > time ? time : maximum_animation_time;
    auto const bounded = minimum_animation_time < time ? limited : minimum_animation_time;
    if (bounded == animation_time) {
        return;
    }
    animation_time = bounded;
    animation_time_changed = true;
    if (element_states_created) {
        release_element_changes();
    }
    if (update_queued) {
        return;
    }
    update_queued = true;
    queue_scene_object_instance_update(this);
}

void SceneObjectInstance::set_scene_object_element_autosprite_rotation_angle(std::int32_t element, float angle) {
    if (!scripted) {
        return;
    }
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(element));
    if (elements.size() <= index) {
        return;
    }
    auto* const object = static_cast<engine::GameObject*>(elements[index].get());
    if (object == nullptr) {
        return;
    }
    auto& state = element_state_at(index);
    if (!state.rotation_angle_changed) {
        state.rotation_angle = object->rotation_angle();
        state.rotation_angle_changed = true;
    }
    object->set_rotation_angle(angle);
}

void SceneObjectInstance::set_scene_object_element_texture_animation_index(std::int32_t element, std::int32_t index) {
    auto const element_index = static_cast<std::size_t>(static_cast<std::int64_t>(element));
    if (elements.size() <= element_index) {
        return;
    }
    auto* const object = static_cast<engine::GameObject*>(elements[element_index].get());
    if (object == nullptr) {
        return;
    }
    auto& state = element_state_at(element_index);
    state.animation_frame_reset = true;
    object->set_animation_frame(static_cast<std::uint32_t>(index));
}

void SceneObjectInstance::set_scene_object_element_entity_color(std::int32_t element, std::int32_t index, engine::Vector4<float> const& color) {
    if (static_cast<std::uint32_t>(index) >= CUSTOM_PARAMETER_COUNT) {
        return;
    }
    auto const element_index = static_cast<std::size_t>(static_cast<std::int64_t>(element));
    if (elements.size() <= element_index) {
        return;
    }
    auto* const object = static_cast<engine::GameObject*>(elements[element_index].get());
    if (object == nullptr) {
        return;
    }
    auto& state = element_state_at(element_index);
    state.set_element_custom_parameter(object, static_cast<std::uint32_t>(index), color);
}

void SceneObjectInstance::scene_object_element_entity_color(std::int32_t element, std::int32_t index, engine::Vector4<float>& color) const {
    if (static_cast<std::uint32_t>(index) >= CUSTOM_PARAMETER_COUNT) {
        return;
    }
    auto const element_index = static_cast<std::size_t>(static_cast<std::int64_t>(element));
    if (elements.size() <= element_index) {
        return;
    }
    auto const* const object = static_cast<engine::GameObject const*>(elements[element_index].get());
    if (object == nullptr) {
        return;
    }
    object->custom_parameter(static_cast<std::uint32_t>(index), color);
}

void SceneObjectInstance::set_scene_object_entity_color(std::int32_t index, engine::Vector4<float> const& color) {
    if (!(static_cast<std::int32_t>(elements.size()) >= 1 && static_cast<std::uint32_t>(index) < CUSTOM_PARAMETER_COUNT)) {
        return;
    }
    auto const count = static_cast<std::uint32_t>(elements.size());
    for (std::size_t element = 0; element != count; ++element) {
        if (elements.size() <= element) {
            continue;
        }
        auto* const object = static_cast<engine::GameObject*>(elements[element].get());
        if (object == nullptr) {
            continue;
        }
        auto& state = element_state_at(element);
        state.set_element_custom_parameter(object, static_cast<std::uint32_t>(index), color);
    }
}

bool SceneObjectInstance::scene_object_element_name(std::int32_t element, std::string* name) const {
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(element));
    if (elements.size() <= index) {
        return false;
    }
    auto* const object = elements[index].get();
    if (object == nullptr) {
        return false;
    }
    auto const* const node = static_cast<engine::Node const*>(static_cast<engine::MovingObject*>(object)->identifier());
    if (node == nullptr) {
        return false;
    }
    *name = node->name;
    return true;
}

bool SceneObjectInstance::element_transform(std::int32_t element, SceneObjectElementTransform* transform) {
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(element));
    auto* const node = mesh_node_at(index);
    if (node == nullptr) {
        return false;
    }
    auto& state = element_state_at(index);
    if (!state.rotation_changed) {
        state.initialize_rotation_state(this, node);
    }
    if (!state.translation_changed) {
        initialize_translation_state(state, node);
    }
    if (!state.scale_changed) {
        initialize_scale_state(state, node);
    }
    transform->rotation = state.rotation.rotation;
    transform->scale = state.scale;
    transform->translation = state.translation;
    return true;
}

bool SceneObjectInstance::element_absolute_matrix(std::int32_t element, engine::Matrix4x4<float>* matrix) {
    refresh(false);
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(element));
    if (elements.size() <= index) {
        return false;
    }
    auto* const object = static_cast<engine::MovingObject*>(elements[index].get());
    if (object == nullptr) {
        return false;
    }
    engine::convert_to_matrix4x4(object->world, *matrix);
    auto const* const node = static_cast<engine::Node const*>(object->identifier());
    if (node != nullptr && !has_flag(node->flags, engine::NodeFlag::without_pivot)) {
        matrix->translate_locally(node->pivot.x, node->pivot.y, node->pivot.z);
    }
    return true;
}

void SceneObjectInstance::set_light_enabled(std::int32_t index, bool directional) {
    if (has_moving_object == 0) {
        return;
    }
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    if (lights.size() <= position) {
        return;
    }
    lights[position].light->directional = directional;
}

void SceneObjectInstance::set_light_color(std::int32_t index, engine::Vector3<float> const* color, bool linear) {
    if (has_moving_object == 0) {
        return;
    }
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    if (lights.size() <= position) {
        return;
    }
    auto* const light = lights[position].light.get();
    if (!linear) {
        light->set_color_from_srgb(*color);
        return;
    }
    light_entity_set_diffuse(light, color);
}

void SceneObjectInstance::add_light_radius(float delta) {
    if (delta == 0.0f) {
        return;
    }
    if (lights.empty()) {
        return;
    }
    for (std::size_t index = 0; index != lights.size(); ++index) {
        auto* const light = lights[index].light.get();
        light->radius = light->radius + delta;
        light->refresh_bounds();
    }
}

std::int32_t SceneObjectInstance::find_light(char const* name) const {
    if (has_moving_object == 0) {
        return -1;
    }
    engine::Model const* model;
    if (game_object != nullptr) {
        model = static_cast<engine::MovingObject*>(game_object.get())->model.get();
    } else {
        model = scene_object->reference.get();
    }
    if (lights.empty()) {
        return -1;
    }
    for (std::size_t index = 0; index != lights.size(); ++index) {
        auto const* const node = model->node_at(lights[index].node_index);
        if (node->light == nullptr) {
            continue;
        }
        if (node->name == name) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

void SceneObjectInstance::light_color(std::int32_t index, engine::Vector3<float>* color, bool linear) const {
    if (has_moving_object == 0) {
        return;
    }
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    if (lights.size() <= position) {
        return;
    }
    auto const* const light = lights[position].light.get();
    *color = linear ? light->color : light->srgb_color;
}

void SceneObjectInstance::set_elements_visible(bool visible) {
    auto const count = static_cast<std::int32_t>(elements.size());
    for (std::int32_t index = 0; index < count; ++index) {
        set_scene_object_element_visible(this, index, visible);
    }
}

namespace {
constexpr std::uint32_t CHANNEL_MASK = 0xff;

SceneObjectInstanceLight* light_at(SceneObjectInstance* instance, std::int32_t light) {
    if (instance->has_moving_object == 0) {
        return nullptr;
    }
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(light));
    if (instance->lights.size() <= index) {
        return nullptr;
    }
    return &instance->lights[index];
}

void queue_light_change(SceneObjectInstance* instance, SceneObjectInstanceLight& light) {
    light.initial_transform_stale = true;
    instance->light_changed = true;
    if (!instance->update_queued) {
        instance->update_queued = true;
        queue_scene_object_instance_update(instance);
    }
}

float channel_fraction(std::uint32_t color, std::uint32_t shift) {
    return static_cast<float>((color >> shift) & CHANNEL_MASK) / 255.0f;
}
}

engine::Model const* SceneObjectInstance::active_model() const {
    if (game_object != nullptr) {
        return static_cast<engine::Model const*>(static_cast<engine::MovingObject const*>(game_object.get())->model.get());
    }
    return scene_object->reference.get();
}

void SceneObjectInstance::set_light_vector(std::int32_t light, engine::Vector3<float> SceneObjectInstanceLight::*field, engine::Vector3<float> const& value) {
    auto* const entry = light_at(this, light);
    if (entry == nullptr) {
        return;
    }
    auto& target = entry->*field;
    if (value.x == target.x && value.y == target.y && value.z == target.z) {
        return;
    }
    target = value;
    queue_light_change(this, *entry);
}

void SceneObjectInstance::set_all_lights_enabled(bool value) {
    auto const count = lights.size();
    if (static_cast<std::int32_t>(count) < 1) {
        return;
    }
    if (!has_moving_object) {
        return;
    }
    auto const limit = static_cast<std::uint32_t>(count);
    for (std::size_t index = 0; index != limit; ++index) {
        if (count <= index) {
            continue;
        }
        lights[index].light->directional = value;
    }
}

void SceneObjectInstance::set_lights_color(float sample_radius, std::uint32_t color) {
    auto const count = lights.size();
    if (static_cast<std::int32_t>(count) < 1) {
        return;
    }
    auto const limit = static_cast<std::uint32_t>(count);
    auto const red = channel_fraction(color, 0);
    auto const green = channel_fraction(color, 8u);
    auto const blue = channel_fraction(color, 16u);
    auto const& descriptions = scene_object->data.light_sources;
    for (std::size_t index = 0; index != limit; ++index) {
        engine::Vector3<float> scaled = {.x = red, .y = green, .z = blue};
        if (descriptions.size() > index) {
            auto const intensity = descriptions[index].intensity;
            scaled = {.x = red * intensity, .y = green * intensity, .z = blue * intensity};
        }
        if (has_moving_object != 0 && count > index) {
            lights[index].light->set_color_from_srgb(scaled);
            if (lights.size() <= index) {
                continue;
            }
            lights[index].light->sample_radius = sample_radius;
            continue;
        }
        if (count > index) {
            lights[index].light->sample_radius = sample_radius;
        }
    }
}

bool SceneObjectInstance::scene_object_light_enabled(std::int32_t light) const {
    if (has_moving_object == 0) {
        return false;
    }
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(light));
    if (lights.size() <= index) {
        return false;
    }
    return lights[index].light->directional;
}

bool SceneObjectInstance::scene_object_light_name(std::int32_t light, std::string* name) const {
    if (has_moving_object == 0) {
        return false;
    }
    auto const* const model = active_model();
    if (model == nullptr) {
        return false;
    }
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(light));
    if (lights.size() <= index) {
        return false;
    }
    auto const* const node = model->node_at(lights[index].node_index);
    if (node->light == nullptr) {
        return false;
    }
    *name = node->name;
    return true;
}

float SceneObjectInstance::scene_object_light_intensity(std::int32_t light) const {
    if (has_moving_object == 0) {
        return 0;
    }
    auto const* const model = active_model();
    if (model == nullptr) {
        return 0;
    }
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(light));
    if (lights.size() <= index) {
        return 0;
    }
    auto const* const node = model->node_at(lights[index].node_index);
    if (node->light == nullptr) {
        return 0;
    }
    return node->light->color_scale;
}

void SceneObjectInstance::set_scene_object_light_color(std::int32_t light, engine::Vector3<float> const& color, bool linear) {
    if (has_moving_object == 0) {
        return;
    }
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(light));
    if (lights.size() <= index) {
        return;
    }
    auto* const entity = lights[index].light.get();
    if (linear) {
        light_entity_set_diffuse(entity, &color);
        return;
    }
    entity->set_color_from_srgb(color);
}

void SceneObjectInstance::set_scene_object_light_enabled(std::int32_t light, bool enabled) {
    if (has_moving_object == 0) {
        return;
    }
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(light));
    if (lights.size() <= index) {
        return;
    }
    lights[index].light->directional = enabled;
}

void SceneObjectInstance::set_scene_object_light_position(std::int32_t light, engine::Vector3<float> const& position) {
    set_light_vector(light, &SceneObjectInstanceLight::initial_position, position);
}

void SceneObjectInstance::set_scene_object_light_spot_direction(std::int32_t light, engine::Vector3<float> const& direction) {
    set_light_vector(light, &SceneObjectInstanceLight::initial_direction, direction);
}

void SceneObjectInstance::set_scene_object_light_spot_up_vector(std::int32_t light, engine::Vector3<float> const& up_vector) {
    set_light_vector(light, &SceneObjectInstanceLight::initial_up, up_vector);
}

std::int32_t SceneObjectInstance::light_for_name(char const* name) {
    if (has_moving_object == 0) {
        return -1;
    }
    auto const* const model = active_model();
    if (lights.empty()) {
        return -1;
    }
    for (std::size_t index = 0; index != lights.size(); ++index) {
        auto const* const node = model->node_at(lights[index].node_index);
        if (node->light != nullptr && node->name == name) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

namespace {
constexpr auto movement_blocked_flags = SceneObjectInstanceFlag::locked | SceneObjectInstanceFlag::hidden;

constexpr std::size_t USER_SLOT_COUNT = 16;

SceneObjectMemento const* checked_memento(engine::RefObject const* memento) {
    if (memento == nullptr) {
        report_wrong_memento_class();
    }
    auto const* const cast = dynamic_cast<SceneObjectMemento const*>(memento);
    if (cast == nullptr) {
        report_wrong_memento_class();
    }
    return cast;
}

bool differs(engine::Vector3<float> const& current, engine::Vector3<float> const& value) {
    return current.x != value.x || current.y != value.y || current.z != value.z;
}
}

PickChangeFlags SceneObjectInstance::modification_flags() const {
    return {.flags = render_flags};
}

engine::IntrusivePointer<engine::RefObject> SceneObjectInstance::create_pick_memento(std::uint64_t index, std::uint64_t argument) {
    engine::IntrusivePointer<engine::RefObject> result;
    if (index != 0) {
        return result;
    }
    std::array<engine::FilePath, USER_SLOT_COUNT> paths;
    if (user_texture_slots != nullptr) {
        for (std::size_t index = 0; index < USER_SLOT_COUNT; ++index) {
            paths[index].assign((*user_texture_slots)[index].path);
        }
    }
    auto const double_transform = pick_frame(0);
    engine::Matrix4x3rm<float> transform;
    engine::convert<float, double>(double_transform, transform);
    auto const selected = pick_selected(0);
    auto const current_flags = flags;
    auto const current_placement_mode = placement_mode;
    ScriptParameterMap script_parameters;
    if (scripts != nullptr) {
        script_parameters = scripts->script_parameters;
    }
    result.reset(new SceneObjectMemento(0, selected, &translation, &scale, &rotation, &transform, &given_name,
                                        has_flag(current_flags, SceneObjectInstanceFlag::keep_uniform_scale),
                                        has_flag(current_flags, SceneObjectInstanceFlag::dims_in_tunnel),
                                        has_flag(current_flags, SceneObjectInstanceFlag::locked),
                                        has_flag(current_flags, SceneObjectInstanceFlag::hidden), current_placement_mode, user_colors,
                                        user_colors_enabled, &script_parameters, &paths, 0, argument));
    return result;
}

bool SceneObjectInstance::restore_pick_memento(engine::RefObject* memento) {
    auto const* const restored = checked_memento(memento);
    if (restored->pick_index != 0) {
        return false;
    }
    engine::JobState job;
    translation = restored->translation;
    rotation = restored->rotation;
    scale = restored->scale;
    flags |= SceneObjectInstanceFlag::transform_dirty;
    if ((scene_object->data.flags & scene_object_flags::world_entity) == 0) {
        given_name = restored->name;
    }
    flags = with_flag(flags, SceneObjectInstanceFlag::keep_uniform_scale, restored->keep_uniform_scale);
    auto current_flags = flags;
    auto const restored_dims_in_tunnel = restored->dims_in_tunnel;
    if (restored_dims_in_tunnel != has_flag(current_flags, SceneObjectInstanceFlag::dims_in_tunnel)) {
        auto const retained_flags = current_flags & ~(SceneObjectInstanceFlag::dims_in_tunnel | SceneObjectInstanceFlag::sky_light_dirty);
        flags = with_flag(retained_flags | SceneObjectInstanceFlag::sky_light_dirty, SceneObjectInstanceFlag::dims_in_tunnel, restored_dims_in_tunnel);
        if (has_flag(current_flags, SceneObjectInstanceFlag::placed)) {
            engine::JobState update_job;
            update_transform(&update_job);
        }
        current_flags = flags;
    }
    auto const locked_updated_flags = with_flag(current_flags, SceneObjectInstanceFlag::locked, restored->locked);
    flags = locked_updated_flags;
    if (restored->hidden != has_flag(current_flags, SceneObjectInstanceFlag::hidden)) {
        flags = with_flag(locked_updated_flags, SceneObjectInstanceFlag::hidden, restored->hidden);
        render_flags = (render_flags & ~visible_render_flag) | ((restored->hidden ? 0u : 1u) << 2);
        if (game_object != nullptr && (has_moving_object != 0 || has_flag(current_flags, SceneObjectInstanceFlag::scene_entity))) {
            game_object->set_render_layers(render_flags);
        }
    }
    placement_mode = restored->placement_mode;
    for (std::size_t index = 0; index < USER_SLOT_COUNT; ++index) {
        user_colors[index] = restored->user_colors[index];
        user_colors_enabled[index] = restored->user_colors_enabled[index];
    }
    if (!restored->script_parameters.empty()) {
        ensure_instance_scripts().script_parameters = restored->script_parameters;
    } else if (scripts != nullptr) {
        scripts->script_parameters.clear();
    }
    finish_script_parameters();
    for (std::size_t index = 0; index < USER_SLOT_COUNT; ++index) {
        set_user_texture(static_cast<std::int32_t>(index), &restored->user_texture_paths[index]);
    }
    update_transform(&job);
    if (auto* const park = scene_object->park; park != nullptr) {
        park->mark_scene_object_instance_changed(this);
    }
    return true;
}

bool SceneObjectInstance::modify_pick(engine::RefObject* memento, PickMoveType type, engine::Vector3<double> const* offset) {
    if (has_flag(flags, movement_blocked_flags)) {
        return false;
    }
    auto const* const moved = checked_memento(memento);
    auto const update_if_live = [this](SceneObjectInstanceFlag previous_flags) {
        if (has_flag(previous_flags, SceneObjectInstanceFlag::placed)) {
            engine::JobState job;
            update_transform(&job);
        }
    };
    if (is_translation_move_type(type)) {
        engine::Vector3<float> moved_translation = {
            .x = static_cast<float>(offset->x + static_cast<double>(moved->translation.x)),
            .y = static_cast<float>(offset->y + static_cast<double>(moved->translation.y)),
            .z = static_cast<float>(offset->z + static_cast<double>(moved->translation.z)),
        };
        clamp_to_park_bounds<float>(moved_translation);
        if (differs(translation, moved_translation)) {
            translation = moved_translation;
            auto const previous_flags = flags;
            flags = previous_flags | SceneObjectInstanceFlag::transform_dirty;
            update_if_live(previous_flags);
        }
    } else if (type >= PickMoveType::rotate_x && type <= PickMoveType::rotate_z) {
        engine::Vector3<float> const moved_rotation = {
            .x = static_cast<float>(offset->x + static_cast<double>(moved->rotation.x)),
            .y = static_cast<float>(offset->y + static_cast<double>(moved->rotation.y)),
            .z = static_cast<float>(offset->z + static_cast<double>(moved->rotation.z)),
        };
        if (differs(rotation, moved_rotation)) {
            rotation = moved_rotation;
            auto const previous_flags = flags;
            flags = previous_flags | SceneObjectInstanceFlag::transform_dirty;
            update_if_live(previous_flags);
        }
    } else if (type >= PickMoveType::rotate_frame_x && type <= PickMoveType::rotate_frame_z) {
        engine::Vector3<double> const no_translation;
        engine::Vector3<double> const unit_scale = {.x = 1.0, .y = 1.0, .z = 1.0};
        engine::Matrix4x3rm<double> offset_matrix;
        compose_transform_frame(*offset, no_translation, unit_scale, offset_matrix);
        engine::Matrix4x3rm<double> memento_matrix;
        engine::convert<double, float>(moved->local_transform, memento_matrix);
        auto const combined = memento_matrix * offset_matrix;
        engine::Vector3<double> combined_rotation;
        engine::Vector3<double> combined_translation;
        engine::Vector3<double> combined_scale;
        decompose_transform_frame(&combined, &combined_rotation, &combined_translation, &combined_scale);
        engine::Vector3<float> const moved_rotation = {
            .x = static_cast<float>(combined_rotation.x),
            .y = static_cast<float>(combined_rotation.y),
            .z = static_cast<float>(combined_rotation.z),
        };
        if (differs(rotation, moved_rotation)) {
            rotation = moved_rotation;
            auto const previous_flags = flags;
            flags = previous_flags | SceneObjectInstanceFlag::transform_dirty;
            update_if_live(previous_flags);
        }
    } else {
        return false;
    }
    if (auto* const park = scene_object->park; park != nullptr) {
        park->mark_scene_object_instance_changed(this);
    }
    return true;
}

bool SceneObjectInstance::set_translation(engine::Vector3<float> const& value) {
    if (engine::same_vector(value, translation)) {
        return false;
    }
    translation = value;
    auto const previous_flags = flags;
    flags = previous_flags | SceneObjectInstanceFlag::transform_dirty;
    if (has_flag(previous_flags, SceneObjectInstanceFlag::placed)) {
        engine::JobState job;
        update_transform(&job);
    }
    return true;
}

void SceneObjectInstance::set_render_flags(std::uint32_t const* value) {
    render_flags = *value;
    if (has_moving_object != 0 && game_object != nullptr) {
        game_object->set_render_layers(*value);
        return;
    }
    if (has_flag(flags, SceneObjectInstanceFlag::scene_entity) && game_object != nullptr) {
        game_object->set_render_layers(*value);
    }
}

namespace {
constexpr std::uint32_t transform_follows_local_flag = 0x8000;

constexpr std::uint32_t unnamed_scenery_blocked_flag = 0x2;
}

bool SceneObjectInstance::name(std::string* path) {
    if ((scene_object->data.flags & unnamed_scenery_blocked_flag) != 0) {
        return false;
    }
    if (given_name.empty()) {
        return false;
    }
    if (!has_flag(flags, SceneObjectInstanceFlag::in_scene)) {
        return false;
    }
    path->assign("scenery/");
    path->append(escape_entity_name_component(given_name));
    return true;
}

bool SceneObjectInstance::supports_move_type(PickMoveType type, std::uint64_t index) const {
    if (has_flag(flags, movement_blocked_flags)) {
        return false;
    }
    switch (static_cast<std::int64_t>(index)) {
    case -15:
        return type == PickMoveType::rotate_frame_x;
    case -14:
        return type == PickMoveType::rotate_frame_y;
    case -13:
        return type == PickMoveType::rotate_frame_z;
    case -12:
        return type >= PickMoveType::translate_frame_free && type <= PickMoveType::translate_frame_z;
    case -11:
        return type == PickMoveType::translate_frame_x;
    case -10:
        return type == PickMoveType::translate_frame_y;
    case -9:
        return type == PickMoveType::translate_frame_z;
    case -8:
        return type >= PickMoveType::translate_free && type <= PickMoveType::translate_z;
    case -7:
        return type == PickMoveType::translate_x;
    case -6:
        return type == PickMoveType::translate_y;
    case -5:
        return type == PickMoveType::translate_z;
    case -4:
        return type == PickMoveType::rotate_x;
    case -3:
        return type == PickMoveType::rotate_y;
    case -2:
        return type == PickMoveType::rotate_z;
    case -1:
    case 0:
        return type >= PickMoveType::translate_free && type <= PickMoveType::rotate_z;
    default:
        return false;
    }
}

engine::Matrix4x3rm<double> SceneObjectInstance::pick_frame(std::uint64_t) const {
    auto const frame_rotation = rotation;
    auto const follows_local = (scene_object->data.flags & transform_follows_local_flag) != 0;
    engine::Vector3<float> const frame_translation = {
        .x = follows_local ? local_transform.rows[0][3] : translation.x,
        .y = follows_local ? local_transform.rows[1][3] : translation.y,
        .z = follows_local ? local_transform.rows[2][3] : translation.z,
    };
    engine::Vector3<float> const unit_scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    engine::Matrix4x3rm<float> frame;
    compose_instance_frame(&frame_rotation, &frame_translation, &unit_scale, &frame);
    engine::Matrix4x3rm<double> result;
    engine::convert<double, float>(frame, result);
    return result;
}

void SceneObjectInstance::finish_script_parameters() {
    if (lights.empty()) {
        return;
    }
    engine::Model* model = nullptr;
    if (has_moving_object != 0 && game_object != nullptr) {
        model = static_cast<engine::Model*>(static_cast<engine::MovingObject*>(game_object.get())->model.get());
    } else {
        model = scene_object->reference.get();
    }
    if (model == nullptr) {
        return;
    }
    auto const& parameters = scene_object->data.scripts.parameters;
    auto* const parameters_end = parameters.data() + parameters.size();
    for (auto const* parameter = parameters.data(); parameter != parameters_end; ++parameter) {
        if (!parameter->light_toggle) {
            continue;
        }
        if (parameter->light_name_pattern.empty()) {
            continue;
        }
        auto value = parameter->default_bool_value;
        if (scripts != nullptr) {
            auto const found = scripts->script_parameters.find(parameter->id);
            if (found != scripts->script_parameters.end()) {
                value = found->second.bool_value;
            }
        }
        auto const pattern = engine::trimmed(parameter->light_name_pattern);
        for (auto const& light : lights) {
            auto* const entity = light.light.get();
            auto const* const node = model->node_at(light.node_index);
            if (node->light == nullptr) {
                continue;
            }
            auto const name = engine::trimmed(node->name);
            auto const matched = engine::wildcard_match(name.c_str(), pattern.c_str(), false);
            if (parameter->light_toggle && matched && parameter->type == ScriptParameterType::bool_value) {
                entity->volume_enabled = value;
            }
        }
    }
}

ScriptParameterValue const* SceneObjectInstance::script_parameter_value(std::string const& name) const {
    if (scripts == nullptr) {
        return nullptr;
    }
    auto const found = scripts->script_parameters.find(name);
    if (found == scripts->script_parameters.end()) {
        return nullptr;
    }
    return &found->second;
}

SceneObjectInstanceScripts& SceneObjectInstance::ensure_instance_scripts() {
    if (scripts == nullptr) {
        scripts = std::make_unique<SceneObjectInstanceScripts>();
    }
    return *scripts;
}

void SceneObjectInstance::set_script_parameters(ScriptParameterMap const* parameters) {
    if (parameters->empty()) {
        if (scripts != nullptr) {
            scripts->script_parameters.clear();
        }
        finish_script_parameters();
        return;
    }
    auto& script_parameters = ensure_instance_scripts().script_parameters;
    if (&script_parameters != parameters) {
        script_parameters = *parameters;
    }
    finish_script_parameters();
}

void SceneObjectInstance::set_script_parameter(std::string const* name, ScriptParameterValue const* value) {
    if (name->empty()) {
        return;
    }
    ensure_instance_scripts().script_parameters.try_emplace(*name, *value);
}

void SceneObjectInstance::bounds(engine::AxisAlignedBoundingBox* bounds) const {
    if ((scene_object->data.flags & scene_object_flags::skinning) != 0 && has_moving_object != 0 && game_object != nullptr) {
        *bounds = {};
        merge_game_object_axis_aligned_bounds(bounds, game_object.get());
        return;
    }
    *bounds = scene_object->bounding_box.transformed(local_transform);
}

void SceneObjectInstance::selection_bounds(engine::OrientedBoundingBox* result) const {
    if ((scene_object->data.flags & scene_object_flags::skinning) != 0 && has_moving_object != 0 && game_object != nullptr) {
        *result = {};
        merge_game_object_bounds(result, game_object.get());
        return;
    }
    engine::OrientedBoundingBox const local = {
        .center = scene_object->bounding_box.center,
        .half_extents = scene_object->bounding_box.half_extents,
        .axes = {{{.x = 1.0f, .y = 0.0f, .z = 0.0f}, {.x = 0.0f, .y = 1.0f, .z = 0.0f}, {.x = 0.0f, .y = 0.0f, .z = 1.0f}}},
    };
    *result = local.transformed(local_transform);
}

engine::Vector3<float> SceneObjectInstance::gizmo_origin() const {
    if ((scene_object->data.flags & scene_object_flags::use_mesh_origin_as_pivot) == 0) {
        return {.x = translation.x, .y = translation.y, .z = translation.z};
    }
    return {.x = local_transform.rows[0][3], .y = local_transform.rows[1][3], .z = local_transform.rows[2][3]};
}

namespace {
constexpr std::uint32_t USER_COLOR_COUNT = 16;

constexpr std::uint32_t USER_TEXTURE_SLOT_COUNT = 16;
}

std::string& SceneObjectInstance::set_name(std::string const& value) {
    return given_name = value;
}

void SceneObjectInstance::set_dims_in_tunnel(bool value) {
    auto const previous_flags = flags;
    auto const dims_in_tunnel = value;
    if (has_flag(previous_flags, SceneObjectInstanceFlag::dims_in_tunnel) == dims_in_tunnel) {
        return;
    }
    auto const retained_flags = previous_flags & ~(SceneObjectInstanceFlag::dims_in_tunnel | SceneObjectInstanceFlag::sky_light_dirty);
    flags = with_flag(retained_flags | SceneObjectInstanceFlag::sky_light_dirty, SceneObjectInstanceFlag::dims_in_tunnel, dims_in_tunnel);
    if (!has_flag(previous_flags, SceneObjectInstanceFlag::placed)) {
        return;
    }
    engine::JobState job;
    update_transform(&job);
}

void SceneObjectInstance::set_placement_mode(InstancePlacementMode value) {
    placement_mode = value;
}

void SceneObjectInstance::set_user_color(std::int32_t slot, bool enabled, std::uint32_t color) {
    ASSERT(static_cast<std::uint32_t>(slot) < USER_COLOR_COUNT);
    user_colors[static_cast<std::uint32_t>(slot)] = color;
    user_colors_enabled[static_cast<std::uint32_t>(slot)] = enabled;
}

bool SceneObjectInstance::user_color_enabled(std::uint32_t slot) const {
    ASSERT(slot < USER_COLOR_COUNT);
    return user_colors_enabled[slot] != 0;
}

std::uint32_t SceneObjectInstance::user_color(std::uint32_t slot) const {
    ASSERT(slot < USER_COLOR_COUNT);
    return user_colors[slot];
}

engine::FilePath const* SceneObjectInstance::user_texture_path(std::uint32_t slot) const {
    if (slot >= USER_TEXTURE_SLOT_COUNT || user_texture_slots == nullptr) {
        return nullptr;
    }
    auto const& path = (*user_texture_slots)[slot].path;
    return path.text.empty() ? nullptr : &path;
}

engine::FilePath* SceneObjectInstance::user_texture_path_for_change(std::uint32_t slot) {
    ASSERT(slot < USER_TEXTURE_SLOT_COUNT);
    ASSERT(user_texture_slots != nullptr);
    return &(*user_texture_slots)[slot].path;
}

bool SceneObjectInstance::is_placed() const {
    switch (placement_mode) {
    case InstancePlacementMode::on_terrain:
        return true;
    case InstancePlacementMode::free:
        return false;
    case InstancePlacementMode::scene_object_default:
        break;
    }
    return ((scene_object->data.flags >> 2) & 1) != 0;
}

namespace {
float valid_scale(float value) {
    return value < 0x1p-22f ? 1.0f : value;
}
}

void SceneObjectInstance::set_script_translation(engine::Vector3<float> const& value) {
    if (!has_moving_object || !scripted) {
        return;
    }
    if (engine::same_vector(value, script_translation)) {
        return;
    }
    script_translation = value;
    transform_changed = true;
    if (update_queued) {
        return;
    }
    update_queued = true;
    queue_scene_object_instance_update(this);
}

void SceneObjectInstance::set_script_scale(engine::Vector3<float> const& value) {
    if (!has_moving_object || !scripted) {
        return;
    }
    engine::Vector3<float> const valid{.x = valid_scale(value.x), .y = valid_scale(value.y), .z = valid_scale(value.z)};
    if (engine::same_vector(valid, script_scale)) {
        return;
    }
    script_scale = valid;
    transform_changed = true;
    if (update_queued) {
        return;
    }
    update_queued = true;
    queue_scene_object_instance_update(this);
}

void SceneObjectInstance::set_script_rotation(engine::Vector3<float> const& value) {
    if (!has_moving_object || !scripted) {
        return;
    }
    if (engine::same_vector(value, script_rotation)) {
        return;
    }
    script_rotation = value;
    transform_changed = true;
    if (update_queued) {
        return;
    }
    update_queued = true;
    queue_scene_object_instance_update(this);
}

double SceneObjectInstance::key_frame_animation_time() const {
    return animation_time;
}

double SceneObjectInstance::maximum_key_frame_animation_time() const {
    return maximum_animation_time;
}

bool SceneObjectInstance::set_scale(engine::Vector3<float> const& value) {
    engine::Vector3<float> const valid{.x = valid_scale(value.x), .y = valid_scale(value.y), .z = valid_scale(value.z)};
    if (engine::same_vector(valid, scale)) {
        return false;
    }
    scale = valid;
    auto const previous_flags = flags;
    flags = previous_flags | SceneObjectInstanceFlag::transform_dirty;
    if (has_flag(previous_flags, SceneObjectInstanceFlag::placed)) {
        engine::JobState job;
        update_transform(&job);
    }
    return true;
}

bool SceneObjectInstance::set_rotation(engine::Vector3<float> const& value) {
    if (engine::same_vector(value, rotation)) {
        return false;
    }
    rotation = value;
    auto const previous_flags = flags;
    flags = previous_flags | SceneObjectInstanceFlag::transform_dirty;
    if (has_flag(previous_flags, SceneObjectInstanceFlag::placed)) {
        engine::JobState job;
        update_transform(&job);
    }
    return true;
}

bool SceneObjectInstance::set_transform(engine::JobState* job, engine::Vector3<float> const* new_translation,
                                          engine::Vector3<float> const* new_scale, engine::Vector3<float> const* new_rotation) {
    auto const original_flags = flags;
    flags = original_flags & ~SceneObjectInstanceFlag::placed;
    auto const translation_changed = !engine::same_vector(*new_translation, translation);
    if (translation_changed) {
        translation = *new_translation;
        flags |= SceneObjectInstanceFlag::transform_dirty;
    }
    auto const scale_changed = set_scale(*new_scale);
    auto rotation_changed = false;
    if (!engine::same_vector(*new_rotation, rotation)) {
        rotation = *new_rotation;
        auto const current_flags = flags;
        flags = current_flags | SceneObjectInstanceFlag::transform_dirty;
        if (has_flag(current_flags, SceneObjectInstanceFlag::placed)) {
            engine::JobState local_job;
            update_transform(&local_job);
        }
        rotation_changed = true;
    }
    auto const changed = translation_changed || scale_changed || rotation_changed;
    auto const live = has_flag(original_flags, SceneObjectInstanceFlag::placed);
    flags = with_flag(flags, SceneObjectInstanceFlag::placed, live);
    if (changed && live) {
        update_transform(job);
    }
    return changed;
}

void SceneObjectInstance::absolute_matrix(engine::Matrix4x4<float>* result) const {
    engine::Matrix4x3rm<float> scripted_frame;
    bool uniform_scale;
    auto const* frame = &local_transform;
    if (scripted) {
        compute_local_transform(true, &script_translation, &script_rotation, &script_scale, &scripted_frame, &uniform_scale);
        frame = &scripted_frame;
    }
    engine::Matrix4x4<float> converted;
    engine::convert_to_matrix4x4<float, float>(*frame, converted);
    *result = converted;
}

namespace {
constexpr std::uint8_t update_load_flag = 0x8;

constexpr std::uint8_t uniform_scale_load_flag = 0x2;
}

engine::Model* SceneObjectInstance::instance_model() const {
    if (has_moving_object != 0 && game_object != nullptr) {
        return static_cast<engine::Model*>(static_cast<engine::MovingObject*>(game_object.get())->model.get());
    }
    return scene_object->reference.get();
}

void SceneObjectInstance::compute_local_transform(bool apply_scene_object_transform, engine::Vector3<float> const* new_translation,
                                                    engine::Vector3<float> const* new_rotation, engine::Vector3<float> const* new_scale,
                                                    engine::Matrix4x3rm<float>* result, bool* uniform_scale) const {
    auto const translation_x = new_translation->x;
    auto const translation_y = new_translation->y;
    auto const translation_z = new_translation->z;
    result->rows[0] = {1.0f, 0.0f, 0.0f, translation_x};
    result->rows[1] = {0.0f, 1.0f, 0.0f, translation_y};
    result->rows[2] = {0.0f, 0.0f, 1.0f, translation_z};
    auto const pivot_at_mesh_origin = (scene_object->data.flags & scene_object_flags::use_mesh_origin_as_pivot) != 0;
    auto offset_x = 0.0f;
    auto offset_y = 0.0f;
    auto offset_z = 0.0f;
    if (apply_scene_object_transform && pivot_at_mesh_origin) {
        offset_x = scene_object->origin.x * new_scale->x;
        offset_y = scene_object->origin.y * new_scale->y;
        offset_z = scene_object->origin.z * new_scale->z;
        result->translate_locally(offset_x, offset_y, offset_z);
    }
    if (new_rotation->y != 0.0f) {
        result->rotate_locally_around_y(new_rotation->y);
    }
    if (new_rotation->x != 0.0f) {
        result->rotate_locally_around_x(new_rotation->x);
    }
    if (new_rotation->z != 0.0f) {
        result->rotate_locally_around_z(new_rotation->z);
    }
    if (apply_scene_object_transform && pivot_at_mesh_origin) {
        result->translate_locally(-offset_x, -offset_y, -offset_z);
    }
    auto const scale_x = new_scale->x;
    auto const scale_y = new_scale->y;
    auto const scale_z = new_scale->z;
    for (auto& row : result->rows) {
        row[0] = scale_x * row[0];
        row[1] = scale_y * row[1];
        row[2] = scale_z * row[2];
    }
    if ((scene_object->load_flags & uniform_scale_load_flag) != 0) {
        auto const absolute_x = std::fabs(scale_x);
        auto const absolute_y = std::fabs(scale_y);
        auto const absolute_z = std::fabs(scale_z);
        *uniform_scale = (absolute_x == absolute_y) && (absolute_x == absolute_z);
    } else {
        *uniform_scale = false;
    }
    if (apply_scene_object_transform) {
        *result *= scene_object->transform;
    }
}

void SceneObjectInstance::update_light_transforms(engine::Matrix4x3rm<float> const* frame) const {
    if (lights.empty()) {
        return;
    }
    auto* const model = instance_model();
    for (auto const* element = lights.data(); element != lights.data() + lights.size(); ++element) {
        auto* const light = element->light.get();
        auto* const node = model->node_at(element->node_index);
        auto* const node_light = node->light.get();
        if (node_light == nullptr) {
            continue;
        }
        element->cache_node->update(animation_time);
        auto transform = *frame;
        transform *= element->cache_node->world;
        engine::Vector3<float> position;
        engine::transform_point_matrix4x3rm_dispatched(transform, element->initial_position, position);
        auto changed = false;
        if (node_light->type == engine::LightType::spot) {
            auto const direction_vector = transform.rotate_vector(element->initial_direction);
            auto const up_vector = transform.rotate_vector(element->initial_up);
            auto const direction = engine::normalized(direction_vector);
            if (direction.x != light->size.x || direction.y != light->size.y || direction.z != light->size.z) {
                light->size = direction;
                changed = true;
            }
            engine::Vector3<float> up;
            if (up_vector.x != 0.0f || up_vector.y != 0.0f || up_vector.z != 0.0f) {
                up = engine::normalized(up_vector);
            } else {
                up = up_vector;
            }
            if (up.x != light->up.x || up.y != light->up.y || up.z != light->up.z) {
                light->up = up;
                changed = true;
            }
        }
        if (position.x != light->direction.x || position.y != light->direction.y || position.z != light->direction.z ||
            light->direction_w != 1.0f) {
            light->direction = position;
            light->direction_w = 1.0f;
            light->refresh_bounds();
            continue;
        }
        if (changed) {
            light->refresh_bounds();
        }
    }
}

void SceneObjectInstance::update_transform(engine::JobState* job) {
    if (!has_flag(flags, SceneObjectInstanceFlag::placed)) {
        return;
    }
    if ((scene_object->load_flags & update_load_flag) == 0) {
        return;
    }
    if (has_flag(flags, SceneObjectInstanceFlag::transform_dirty)) {
        bool uniform_scale;
        compute_local_transform(true, &translation, &rotation, &scale, &local_transform, &uniform_scale);
        flags = with_flag(flags, SceneObjectInstanceFlag::uniform_scale, uniform_scale);
        auto update_hierarchy = false;
        if (has_moving_object && game_object != nullptr) {
            static_cast<engine::MovingObject*>(game_object.get())->set_local_frame(&local_transform);
            update_hierarchy = true;
        } else if (has_flag(flags, SceneObjectInstanceFlag::scene_entity) && game_object != nullptr) {
            std::int32_t mirrored = 0;
            if (legacy_park_second_threshold != 0) {
                std::string protocol;
                scene_object->path.get_protocol(protocol);
                mirrored = protocol != "intern" ? 1 : 0;
            }
            engine::ShaderFlag construction_flags{};
            static_cast<engine::RenderObject*>(game_object.get())->construct_from_model(job, &construction_flags, &mirrored, scene_object->reference.get(),
                                                                                       &local_transform);
            set_requested_render_layers(game_object.get(), render_flags, this);
            update_hierarchy = true;
        }
        if (update_hierarchy) {
            game_object->update_hierarchy(true, false, 0);
        }
        flags &= ~SceneObjectInstanceFlag::transform_dirty;
    }
    if (has_flag(flags, SceneObjectInstanceFlag::sky_light_dirty) && game_object != nullptr) {
        auto factor = 1.0f;
        if (has_flag(flags, SceneObjectInstanceFlag::dims_in_tunnel)) {
            factor = engine::srgb_to_linear(0.135f);
        }
        game_object->set_sky_light_factor(factor, true);
        flags &= ~SceneObjectInstanceFlag::sky_light_dirty;
    }
    apply_user_colors();
    update_light_transforms(&local_transform);
}

void SceneObjectInstance::play_begin() {
    if (has_flag(flags, SceneObjectInstanceFlag::play_started)) {
        return;
    }
    script_transform_captured = 0;
    script_transform = engine::Matrix4x3rm<float>::identity();
    script_translation = translation;
    script_rotation = rotation;
    script_scale = scale;
    element_states = {};
    bone_states = {};
    transform_changed = false;
    script_transform_changed = false;
    light_changed = false;
    hierarchy_changed = false;
    light_transforms_pending = false;
    element_states_created = false;
    scripted = true;
    animation_time_changed = false;
    update_cost = 0;
    for (std::size_t index = 0; index != lights.size(); ++index) {
        auto& light = lights[index];
        light.initial_position = light.position;
        light.initial_direction = light.direction;
        light.initial_up = light.up;
        light.initial_directional = light.light->directional;
        light.initial_transform_stale = false;
    }
    minimum_animation_time = 0;
    maximum_animation_time = 0;
    animation_time = 0;
    engine::Model* model;
    if ((scene_object->data.flags & scene_object_flags::world_entity) == 0) {
        auto* const root = scene_object->root_object.get();
        if (root == nullptr) {
            return;
        }
        model = static_cast<engine::Model*>(static_cast<engine::MovingObject*>(root)->model.get());
    } else {
        model = scene_object->reference.get();
    }
    if (model == nullptr) {
        return;
    }
    if (!model->time_range(&minimum_animation_time, &maximum_animation_time)) {
        minimum_animation_time = 0;
        maximum_animation_time = 0;
    }
    if (!has_flag(flags, SceneObjectInstanceFlag::animated)) {
        return;
    }
    if (!(maximum_animation_time > minimum_animation_time)) {
        return;
    }
    if (has_flag(flags, SceneObjectInstanceFlag::random_animation_start)) {
        auto const fraction = engine::random_fraction();
        animation_time = minimum_animation_time * (1.0 - fraction) + fraction * maximum_animation_time;
    } else {
        animation_time = minimum_animation_time;
    }
    if (animation_time != 0.0) {
        animation_time_changed = true;
        if (!update_queued) {
            update_queued = true;
            queue_scene_object_instance_update(this);
        }
    }
    if (has_flag(flags, SceneObjectInstanceFlag::tick_registered)) {
        return;
    }
    flags |= SceneObjectInstanceFlag::tick_registered;
    engine::register_tick_entity(this, true);
}

namespace {
void mark_node_cache_dirty(engine::NodeRuntimeCacheNode* node) {
    node->dirty = true;
    node->rotation_fixed = false;
    node->translation_fixed = false;
    node->scale_fixed = false;
}
}

void SceneObjectInstance::play_end() {
    if (has_flag(flags, SceneObjectInstanceFlag::play_started)) {
        return;
    }
    if (animation_time != 0.0) {
        animation_time = 0;
        animation_time_changed = true;
    }
    auto const current_flags = flags;
    if (has_flag(current_flags, SceneObjectInstanceFlag::tick_registered)) {
        flags = current_flags & ~SceneObjectInstanceFlag::tick_registered;
        engine::unregister_tick_entity(this);
    }
    maximum_animation_time = 0;
    if (has_moving_object != 0 && game_object != nullptr) {
        auto* const object = static_cast<engine::MovingObject*>(game_object.get());
        auto changed = animation_time_changed != 0;
        if (script_transform_captured != 0) {
            object->set_local_frame(&script_transform);
            changed = true;
        }
        if (element_states.size() != 0) {
            auto* const states = element_states.data();
            for (std::size_t index = 0; index != element_states.size(); ++index) {
                if (elements.size() <= index) {
                    continue;
                }
                auto* const element = static_cast<engine::MovingObject*>(elements[index].get());
                if (element == nullptr) {
                    continue;
                }
                auto& state = states[index];
                apply_element_state(state, element);
                if (state.settle_element_changes(changed) && element->node_cache_node != nullptr) {
                    mark_node_cache_dirty(element->node_cache_node.get());
                }
            }
        }
        if (bone_states.size() != 0) {
            auto* const states = bone_states.data();
            for (std::size_t index = 0; index != bone_states.size(); ++index) {
                if (bones.size() <= index) {
                    continue;
                }
                if (states[index].settle_element_changes(changed)) {
                    auto* const cache_node = bones[index].cache_node.get();
                    if (cache_node != nullptr) {
                        mark_node_cache_dirty(cache_node);
                    }
                }
            }
        }
        element_states_created = false;
        for (std::size_t index = 0; index != lights.size(); ++index) {
            auto& light = lights[index];
            light.light->directional = light.initial_directional;
            if (!light.initial_transform_stale) {
                continue;
            }
            light.initial_position = light.position;
            light.initial_direction = light.direction;
            light.initial_up = light.up;
            changed = true;
            light.initial_transform_stale = false;
        }
        if (changed) {
            transform_changed = false;
            script_transform_changed = false;
            light_changed = true;
            animation_time_changed = 0;
            static_cast<engine::MovingObject*>(game_object.get())->set_animation_time(animation_time);
            light_changed = false;
            hierarchy_changed = true;
            light_transforms_pending = false;
            update_light_transforms(&object->local_frame);
            if (hierarchy_changed && has_moving_object && game_object != nullptr) {
                hierarchy_changed = false;
                game_object->update_hierarchy(true, false, 0);
            }
        }
        element_states = {};
        bone_states = {};
    }
    if (update_queued) {
        update_queued = false;
        remove_pending_scene_object_instance();
    }
    transform_changed = false;
    scripted = false;
    animation_time_changed = false;
    script_transform_changed = false;
    light_changed = false;
    hierarchy_changed = false;
    light_transforms_pending = false;
}

namespace {
constexpr std::int32_t MINIMUM_FRAME_COUNT = 2;

engine::Node const* element_node(engine::RefObject* element) {
    return static_cast<engine::Node const*>(static_cast<engine::MovingObject*>(element)->identifier());
}
}

void SceneObjectInstance::release_element_changes() {
    element_states_created = false;
    for (std::size_t index = 0; index != element_states.size(); ++index) {
        if (elements.size() <= index) {
            continue;
        }
        auto* const element = elements[index].get();
        if (element == nullptr) {
            continue;
        }
        auto& state = element_states[index];
        auto changed = false;
        if (state.translation_changed) {
            auto const* const node = element_node(element);
            if (node != nullptr && static_cast<std::int32_t>(node->translation_keys.size()) >= MINIMUM_FRAME_COUNT) {
                state.translation_changed = false;
                changed = true;
            }
        }
        if (state.rotation_changed) {
            auto const* const node = element_node(element);
            if (node != nullptr && static_cast<std::int32_t>(node->rotation_keys.size()) >= MINIMUM_FRAME_COUNT) {
                state.rotation_changed = false;
                changed = true;
            }
        }
        auto third_cleared = false;
        if (state.scale_changed) {
            auto const* const node = element_node(element);
            if (node != nullptr && static_cast<std::int32_t>(node->scale_keys.size()) >= MINIMUM_FRAME_COUNT) {
                state.scale_changed = false;
                third_cleared = true;
            }
        }
        if (!third_cleared && !changed) {
            continue;
        }
        auto* const node = static_cast<engine::MovingObject*>(element)->node_cache_node.get();
        if (node != nullptr) {
            mark_node_cache_dirty(node);
        }
    }
    for (std::size_t index = 0; index != bone_states.size(); ++index) {
        if (bones.size() <= index) {
            continue;
        }
        auto& state = bone_states[index];
        auto const second_changed = state.translation_changed;
        if (second_changed) {
            state.translation_changed = false;
        }
        if (state.rotation_changed) {
            state.rotation_changed = false;
            state.scale_changed = false;
        } else if (state.scale_changed) {
            state.scale_changed = false;
        } else if (!second_changed) {
            continue;
        }
        auto* const node = bones[index].cache_node.get();
        if (node != nullptr) {
            mark_node_cache_dirty(node);
        }
    }
}

void SceneObjectInstance::tick_in_parallel(engine::TickEntityData const* data) {
    if (!has_flag(flags, SceneObjectInstanceFlag::animated)) {
        return;
    }
    if (data->paused || !data->last_step) {
        return;
    }
    auto const minimum = minimum_animation_time;
    auto const maximum = maximum_animation_time;
    if (!(maximum > minimum)) {
        return;
    }
    auto const current = animation_time;
    auto next = current + static_cast<double>(data->frame_time);
    if (next > maximum) {
        auto const span = maximum - minimum;
        auto const excess = next - maximum;
        auto const remainder = std::fmod(excess, span);
        auto const wrapped = excess < span ? excess : remainder;
        next = minimum + wrapped;
        auto const upper = next < maximum ? next : maximum;
        next = next > minimum ? upper : minimum;
    }
    if (next == current) {
        return;
    }
    animation_time = next;
    animation_time_changed = true;
    if (element_states_created) {
        release_element_changes();
    }
    if (update_queued) {
        return;
    }
    update_queued = true;
    queue_scene_object_instance_update(this);
}

void SceneObjectInstance::commit_light_transforms(bool animated, engine::MovingObject* object) {
    if (!animated || !light_transforms_pending) {
        return;
    }
    light_transforms_pending = false;
    update_light_transforms(&object->local_frame);
}

void SceneObjectInstance::refresh(bool animated) {
    if (has_moving_object == 0) {
        return;
    }
    auto* const object = static_cast<engine::MovingObject*>(game_object.get());
    if (object == nullptr) {
        return;
    }
    auto const commits_to_nodes = [this] { return script_transform_changed; };
    if (transform_changed) {
        if (!script_transform_captured) {
            script_transform = object->local_frame;
            script_transform_captured = true;
        }
        engine::Matrix4x3rm<float> frame;
        bool uniform_scale;
        compute_local_transform(true, &script_translation, &script_rotation, &script_scale, &frame, &uniform_scale);
        object->set_local_frame(&frame);
    }
    if (commits_to_nodes()) {
        if (element_states.size() != 0) {
            for (std::size_t index = 0; index != element_states.size(); ++index) {
                auto& state = element_states[index];
                if (!state.node_transform_pending || !state.script_transformed) {
                    continue;
                }
                state.node_transform_pending = false;
                if (elements.size() <= index) {
                    continue;
                }
                auto* const element = static_cast<engine::MovingObject*>(elements[index].get());
                if (element == nullptr) {
                    continue;
                }
                auto* const node = element->node_cache_node.get();
                if (node == nullptr) {
                    continue;
                }
                state.apply_pending_node_transform(node);
            }
        }
        if (bone_states.size() != 0) {
            for (std::size_t index = 0; index != bone_states.size(); ++index) {
                auto& state = bone_states[index];
                if (!state.node_transform_pending || !state.script_transformed) {
                    continue;
                }
                state.node_transform_pending = false;
                if (bones.size() <= index) {
                    continue;
                }
                auto* const node = bones[index].cache_node.get();
                if (node == nullptr) {
                    continue;
                }
                state.apply_pending_node_transform(node);
            }
        }
    } else if (!transform_changed && !light_changed && !animation_time_changed) {
        commit_light_transforms(animated, object);
        return;
    }
    if (transform_changed || commits_to_nodes() || animation_time_changed) {
        transform_changed = false;
        script_transform_changed = false;
        animation_time_changed = 0;
        object->set_animation_time(animation_time);
        hierarchy_changed = true;
        light_changed = false;
        light_transforms_pending = true;
    } else if (light_changed) {
        hierarchy_changed = true;
        light_changed = false;
        light_transforms_pending = true;
    }
    commit_light_transforms(animated, object);
}

namespace {
constexpr std::uint32_t MAXIMUM_USER_TEXTURE_SLOT = 15;

}

SceneObjectInstanceUserTextureSlots* SceneObjectInstance::acquire_user_texture_slots() {
    if (user_texture_slots == nullptr) {
        user_texture_slots = std::make_unique<SceneObjectInstanceUserTextureSlots>();
    }
    return user_texture_slots.get();
}

bool SceneObjectInstance::apply_texture_message(void* message_pointer) {
    auto* const message = static_cast<engine::EntityMessageGetEntityTex*>(message_pointer);
    auto const index = message->value;
    if (index > MAXIMUM_USER_TEXTURE_SLOT) {
        message->texture = std::static_pointer_cast<engine::Texture const>(engine::create_constant_color_texture(0xff000000, false));
        return true;
    }
    auto& slot = (*acquire_user_texture_slots())[index];
    auto const texture_flags = message->flags;
    auto& bindings = slot.bindings;
    auto binding = std::find_if(bindings.begin(), bindings.end(), [texture_flags](auto const& candidate) { return candidate.flags == texture_flags; });
    if (binding == bindings.end()) {
        binding = bindings.insert(bindings.end(), SceneObjectInstanceUserTextureBinding{});
        binding->flags = texture_flags;
    }
    auto const& definitions = scene_object->data.user_texture_slots;
    if (binding->texture.get() == nullptr) {
        engine::FilePath path;
        if (!slot.path.text.empty()) {
            path.assign(slot.path);
        } else if (definitions.size() > index) {
            path.assign(definitions[index].path);
        }
        if (path.text.empty()) {
            engine::FilePath fallback("base:data/textures/fx/black.png");
            path.assign_moved(fallback);
        }
        engine::JobState job;
        std::shared_ptr<engine::Texture> returned = engine::create_constant_color_texture(0xffd3d3d3, has_flag(texture_flags, engine::TextureFlag::srgb));
        std::shared_ptr<engine::Texture> placeholder = std::move(returned);
        auto request_flags = texture_flags;
        auto result = engine::request_texture(&placeholder, &path, engine::PixelFormat::rgba8, &request_flags, nullptr);
        binding->texture = std::move(result);
    }
    if (binding->texture.get() == nullptr) {
        return message->texture.get() != nullptr;
    }
    if (binding->texture->load_failed && definitions.size() > index) {
        auto const& definition_path = definitions[index].path;
        if (binding->texture->path()->text != definition_path.text) {
            std::shared_ptr<engine::Texture> restored = binding->texture->placeholder();
            std::shared_ptr<engine::Texture> placeholder = std::move(restored);
            auto request_flags = message->flags;
            auto result = engine::request_texture(&placeholder, &definition_path, engine::PixelFormat::rgba8, &request_flags, nullptr);
            binding->texture = std::move(result);
        }
    }
    message->texture = std::static_pointer_cast<engine::Texture const>(*binding->texture->visible_texture());
    return message->texture.get() != nullptr;
}

void SceneObjectInstance::set_user_texture(std::int32_t slot, engine::FilePath const* texture) {
    auto const index = static_cast<std::uint32_t>(slot);
    if (index > MAXIMUM_USER_TEXTURE_SLOT) {
        return;
    }
    if (scene_object->data.user_texture_slots.size() <= index) {
        return;
    }
    auto& entry = (*acquire_user_texture_slots())[index];
    if (entry.path.text == texture->text) {
        return;
    }
    entry.path.assign(*texture);
    entry.bindings.clear();
}
}
