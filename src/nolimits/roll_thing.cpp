#include "nolimits/car.hpp"

#include "engine/allege.hpp"
#include "engine/entity.hpp"
#include "engine/entity_message.hpp"
#include "engine/game_object.hpp"
#include "engine/game_object_message.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/moving_camera_object.hpp"
#include "engine/moving_mesh_object.hpp"
#include "engine/moving_object.hpp"
#include "engine/node.hpp"
#include "engine/entity_message_get_entity_tex.hpp"
#include "engine/quaternion.hpp"
#include "engine/texture.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/string_tools.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/get_description_entity_message.hpp"
#include "nolimits/roll_thing_objects.hpp"
#include "nolimits/train.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace nolimits {
void RollThing::set_on_track(bool all_bogies_on_track) {
    on_track = all_bogies_on_track;
}

void RollThing::update(float) {
}

engine::Matrix4x3rm<double> const* RollThing::current_frame() const {
    return nullptr;
}

void RollThing::apply_pose() {
}

Car* RollThing::carrier() const {
    return nullptr;
}

void RollThing::reset(void*) {
    for (auto& animation : restraint_animations) {
        animation.value = -1;
    }
}

void RollThing::shrink_rendered_objects() {
    rendered_objects.shrink_to_fit();
}

void RollThing::update_rendered_objects() {
    auto const objects_changed = has_changed(RollThingChange::objects_changed);
    if (objects_changed) {
        for (auto const& rendered : rendered_objects) {
            rendered.object->update_hierarchy(true, false, 0);
        }
        clear_change(RollThingChange::objects_changed);
    }
    auto const sky_light_changed = sky_light_factor != applied_sky_light_factor;
    if (sky_light_changed) {
        applied_sky_light_factor = sky_light_factor;
    }
    if (objects_changed || sky_light_changed) {
        for (auto const& rendered : rendered_objects) {
            rendered.object->set_sky_light_factor(applied_sky_light_factor, true);
        }
    }
    clear_change(RollThingChange::render_pending);
}

void RollThing::update_harness_animation() {
    if (rendered_objects.empty() || restraint_animations.empty()) {
        return;
    }
    auto const position = train->harness_position;
    if (harness_objects_animated) {
        auto const harness_target = train->harness_motion == HarnessMotion::closing ? 2.0f - position : position;
        auto& animation = restraint_animations.front();
        auto const value = animation.scale * static_cast<double>(harness_target);
        if (value == animation.value) {
            return;
        }
        animation.value = value;
        for (auto const& object : animation.objects) {
            if (set_animation_time(*object, value)) {
                mark_changed(RollThingChange::objects_changed);
            }
        }
        return;
    }
    auto const restraint_position = !train->coaster_style->train_shape.new_harness_animation_reversed ? 1.0f - position : position;
    auto const progress = static_cast<double>(restraint_position > 0.0f ? std::fmin(restraint_position, 1.0f) : 0.0f);
    for (auto& animation : restraint_animations) {
        if (animation.objects.empty()) {
            continue;
        }
        auto const animated = animation.scale * progress;
        if (animated == animation.value) {
            continue;
        }
        animation.value = animated;
        for (auto const& object : animation.objects) {
            if (set_animation_time(*object, animated)) {
                mark_changed(RollThingChange::objects_changed);
            }
        }
    }
}

void RollThing::animate_wheels() {
    auto const travel = train->wheel_travel;
    if (travel != 0) {
        for (auto& wheel : wheel_animations) {
            auto const turned = travel * wheel.rate + wheel.phase;
            wheel.phase = turned - std::floor(turned);
            set_animation_time(*wheel.object, static_cast<double>(wheel.phase));
        }
    }
}

void RollThing::update_animations() {
    update_harness_animation();
    animate_wheels();
    update_rendered_objects();
}

void RollThing::view_frame(engine::Matrix4x3rm<float>& frame) const {
    auto const* const style = train->owner_coaster->style.get();
    auto const* const carried_by = carrier();
    auto const* const source = carried_by == nullptr ? this : carried_by;
    auto const* const current = source->current_frame();
    if (current == nullptr) {
        frame = engine::Matrix4x3rm<float>::identity();
        return;
    }
    engine::convert(*current, frame);
    if (train == nullptr) {
        return;
    }
    auto const& eye_offset = style->train_shape.eye_offset;
    frame.translate_locally(eye_offset.x, eye_offset.y, eye_offset.z);
}

void RollThing::view_position(engine::Vector3<float>& position) const {
    auto const* const current = current_frame();
    if (current == nullptr) {
        position = {};
        return;
    }
    engine::Matrix4x3rm<float> frame;
    engine::convert(*current, frame);
    if (train != nullptr && train->owner_coaster != nullptr) {
        auto const& shape = train->owner_coaster->style->train_shape;
        auto const& offset = !shape.alternative_eye_offset_used ? shape.eye_offset : shape.alternative_eye_offset;
        frame.translate_locally(offset.x, offset.y, offset.z);
    }
    position = {.x = frame.rows[0][3], .y = frame.rows[1][3], .z = frame.rows[2][3]};
}

namespace {
constexpr std::int32_t MINIMUM_CAR_INDEX = -1;

constexpr RollThingChange initial_change_flags = RollThingChange::placement | RollThingChange::pose | RollThingChange::render_pending;

bool is_valid_car_index(std::int32_t index) {
    return index >= MINIMUM_CAR_INDEX && index <= INT16_MAX;
}
}

RollThing::RollThing(std::int32_t index) {
    if (!is_valid_car_index(index)) {
        engine::throw_runtime_exception("invalid car index");
    }
    car_index = static_cast<std::uint16_t>(index);
    change_flags = initial_change_flags;
}

void RollThing::apply_pose_if_changed() {
    auto const pose_changes = RollThingChange::placement | RollThingChange::pose;
    if ((change_flags & pose_changes) == RollThingChange{}) {
        return;
    }
    apply_pose();
    change_flags = (change_flags & ~pose_changes) | RollThingChange::pose_applied;
}

bool RollThing::on_entity_message(engine::GameObject*, void* message) {
    if (train == nullptr) {
        return false;
    }
    switch (static_cast<engine::EntityMessage const*>(message)->type) {
    case engine::GameObjectMessageType::texture: {
        auto* const texture_message = static_cast<engine::EntityMessageGetEntityTex*>(message);
        if (texture_message->value == 1) {
            texture_message->texture = std::static_pointer_cast<engine::Texture const>(train->wheel_textures[0]);
            return true;
        }
        if (texture_message->value != 0) {
            return false;
        }
        texture_message->texture = std::static_pointer_cast<engine::Texture const>(train->wheel_textures[train->wheel_texture_level]);
        return true;
    }
    case engine::GameObjectMessageType::user_defined: {
        auto* const description_message = static_cast<GetDescriptionEntityMessage*>(message);
        if (description_message->identifier != GetDescriptionEntityMessage::message_identifier()) {
            return false;
        }
        auto& description = description_message->description;
        description = "rollthing";
        if (train->owner_coaster != nullptr) {
            description += " coaster=";
            description += train->owner_coaster->name();
        }
        description += " train=";
        description += std::to_string(train->index);
        for (std::int32_t bogie_index = 0; bogie_index < train->bogie_count; ++bogie_index) {
            if (train->bogie(bogie_index) == this) {
                description += " bogie=";
                description += std::to_string(bogie_index);
            }
        }
        auto const car_count = static_cast<std::int32_t>(train->cars.size());
        for (std::int32_t car_index = 0; car_index < car_count; ++car_index) {
            if (&train->car_at(car_index) == this) {
                description += " car=";
                description += std::to_string(car_index);
            }
        }
        return true;
    }
    default:
        return false;
    }
}

void RollThing::set_sky_light_factor(float factor) {
    if (factor == sky_light_factor) {
        clear_change(RollThingChange::sky_light_changed);
        return;
    }
    mark_changed(RollThingChange::sky_light_changed);
    sky_light_factor = factor;
}

namespace {
bool is_digit_character(std::int32_t character) {
    return character >= '0' && character <= '9';
}

std::int32_t digit_pair_index(std::uint8_t tens, std::int8_t ones) {
    return static_cast<std::int32_t>(tens) * 10 + static_cast<std::int32_t>(static_cast<std::uint8_t>(ones)) - 0x210;
}

bool name_precedes(std::string const& name, std::string const& other) {
    auto const length = name.size();
    auto const other_length = other.size();
    auto const common = other_length < length ? other_length : length;
    if (common != 0) {
        auto const order = std::memcmp(name.data(), other.data(), common);
        if (order != 0) {
            return order < 0;
        }
    }
    return length < other_length;
}
}

void RollThing::add_rendered_object(engine::GameObject* object, engine::Matrix4x3rm<float> const* frame) {
    auto* const stored = object;
    if (stored == nullptr) {
        return;
    }
    change_flags |= RollThingChange::placement | RollThingChange::render_pending;
    rendered_objects.push_back({.object = engine::IntrusivePointer<engine::GameObject>::retained(stored), .local_frame = *frame});
    if (train != nullptr) {
        stored->set_entity_message_delegate(this, true);
        collect_animated_objects();
    }
    stored->add_to_octree();
    update_object_frames();
    update_animations();
}

void RollThing::collect_animated_objects() {
    view_points.clear();
    restraint_animations.clear();
    harness_objects_animated = false;
    auto harness_systems_mixed = false;

    for (auto const& rendered : rendered_objects) {
        auto* const object = rendered.object.get();
        bool any = false;
        auto const count = child_count(object, any);
        if (!any) {
            continue;
        }
        for (std::uint32_t index = 0; index != count; ++index) {
            auto* const child = child_at(object, index);
            if (child == nullptr) {
                continue;
            }
            auto* const mesh = dynamic_cast<engine::MovingMeshObject*>(child);
            if (mesh == nullptr) {
                continue;
            }
            auto* const node = mesh->mesh_node.get();
            if (node == nullptr) {
                continue;
            }
            auto const& name = node->name;
            double minimum = 0;
            double maximum = 0;
            if (engine::starts_with(name.c_str(), "HARNESS")) {
                auto const has_range = node->time_range(&minimum, &maximum);
                auto const scaled = (has_range ? maximum : 0.0) * 0.5;
                if (restraint_animations.empty()) {
                    restraint_animations.emplace_back();
                    harness_objects_animated = true;
                } else {
                    harness_systems_mixed = harness_systems_mixed || !harness_objects_animated;
                }
                auto& animation = restraint_animations.front();
                if (scaled > animation.scale) {
                    animation.scale = scaled;
                }
                animation.objects.push_back(engine::IntrusivePointer<engine::GameObject>::retained(child));
                continue;
            }
            if (collect_wheel_animation(&wheel_animations, child)) {
                continue;
            }
            if (name.size() < 9) {
                continue;
            }
            auto const* const text = name.data();
            if (text[0] != 'H' || text[1] != 'A' || text[2] != 'R' || text[5] != 'N' || text[6] != 'E' || text[7] != 'S' || text[8] != 'S') {
                continue;
            }
            auto const tens = static_cast<std::uint8_t>(text[3]);
            if (!is_digit_character(tens)) {
                continue;
            }
            auto const ones = static_cast<std::int8_t>(text[4]);
            if (!is_digit_character(ones)) {
                continue;
            }
            minimum = 0;
            maximum = 0;
            if (!node->time_range(&minimum, &maximum)) {
                maximum = 0;
            }
            auto const slot = static_cast<std::uint32_t>(digit_pair_index(tens, ones));
            auto const existing = static_cast<std::uint64_t>(restraint_animations.size());
            if (slot >= existing) {
                restraint_animations.resize(slot + 1);
            }
            auto& animation = restraint_animations[slot];
            animation.objects.push_back(engine::IntrusivePointer<engine::GameObject>::retained(child));
            if (maximum > animation.scale) {
                animation.scale = maximum;
            }
            harness_systems_mixed = harness_systems_mixed || harness_objects_animated;
        }
    }
    if (harness_systems_mixed) {
        engine::log_warning("Old and new harness system used at the same time (Style ID=%d)\n",
                            static_cast<std::int32_t>(train->owner_coaster->style->style_id));
    }

    for (auto const& rendered : rendered_objects) {
        auto* const object = rendered.object.get();
        bool any = false;
        auto const count = child_count(object, any);
        if (!any) {
            continue;
        }
        for (std::uint32_t index = 0; index != count; ++index) {
            auto* const child = child_at(object, index);
            if (child == nullptr) {
                continue;
            }
            auto* const camera = dynamic_cast<engine::MovingCameraObject*>(child);
            if (camera == nullptr) {
                continue;
            }
            auto* const camera_node = camera->camera_node.get();
            if (camera_node->camera_transform == nullptr) {
                continue;
            }
            auto const& name = camera_node->name;
            if (!engine::starts_with(name.c_str(), "HEAD")) {
                continue;
            }
            if (harness_objects_animated && !restraint_animations.empty()) {
                restraint_animations.front().objects.push_back(engine::IntrusivePointer<engine::GameObject>::retained(child));
            } else if (name.size() == 6) {
                auto const* const text = name.data();
                auto const tens = static_cast<std::uint8_t>(text[4]);
                auto const ones = static_cast<std::int8_t>(text[5]);
                if (is_digit_character(tens) && is_digit_character(ones)) {
                    auto const slot = static_cast<std::uint32_t>(digit_pair_index(tens, ones));
                    if (slot < static_cast<std::uint64_t>(restraint_animations.size())) {
                        restraint_animations[slot].objects.push_back(engine::IntrusivePointer<engine::GameObject>::retained(child));
                    }
                }
            }
            auto position = view_points.begin();
            for (; position != view_points.end(); ++position) {
                auto* const existing = static_cast<engine::MovingCameraObject*>(position->get());
                if (name_precedes(name, existing->camera_node->name)) {
                    break;
                }
            }
            view_points.insert(position, engine::IntrusivePointer<engine::GameObject>::retained(camera));
            ASSERT(view_points.size() < std::size_t(INT32_MAX));
        }
    }
}

void RollThing::apply_named_frames(std::int32_t count, NamedFrameBinding const* bindings) {
    for (auto const& rendered : rendered_objects) {
        auto* const holder = rendered.object.get();
        bool any = false;
        auto const child_total = child_count(holder, any);
        auto const total = child_total == 0 ? 1u : child_total;
        for (std::uint32_t index = 0; index != total; ++index) {
            auto* const part = child_total == 0 ? static_cast<engine::MovingObject*>(holder) : child_at(holder, index);
            auto const* const node = static_cast<engine::Node const*>(part->identifier());
            if (count < 1 || node == nullptr) {
                continue;
            }
            auto const last = static_cast<std::int64_t>(count) - 1;
            auto found = std::int64_t{-1};
            auto const& node_name = node->name;
            for (auto candidate = last; candidate >= 0 && found < 0; --candidate) {
                auto const* name = bindings[candidate].name;
                if (name != nullptr && engine::starts_with(node_name.c_str(), name)) {
                    found = candidate;
                }
            }
            for (auto candidate = last; candidate >= 0 && found < 0; --candidate) {
                auto const* name = bindings[candidate].name;
                if (name == nullptr) {
                    continue;
                }
                for (auto const* ancestor = node->parent.get(); ancestor != nullptr; ancestor = ancestor->parent.get()) {
                    if (engine::starts_with(ancestor->name.c_str(), name)) {
                        found = candidate;
                        break;
                    }
                }
            }
            for (auto candidate = last; candidate >= 0 && found < 0; --candidate) {
                if (bindings[candidate].name == nullptr) {
                    found = candidate;
                }
            }
            if (found < 0) {
                continue;
            }
            auto const& target = *bindings[found].frame;
            if (!rendered.local_frame.is_identity()) {
                auto combined = target;
                combined *= rendered.local_frame;
                if (combined != part->local_frame) {
                    part->set_local_frame(&combined);
                    change_flags |= RollThingChange::objects_changed;
                }
                continue;
            }
            if (target != part->local_frame) {
                part->set_local_frame(&target);
                change_flags |= RollThingChange::objects_changed;
            }
        }
    }
}

void RollThing::update_animations(bool visible) {
    if (visible) {
        auto const travel = train->wheel_travel;
        if (travel != 0) {
            for (auto& wheel : wheel_animations) {
                auto const turned = travel * wheel.rate + wheel.phase;
                wheel.phase = turned - std::floor(turned);
                set_animation_time(*wheel.object, static_cast<double>(wheel.phase));
            }
        }
    }
    if (!has_changed(RollThingChange::pose_applied) && !has_changed(RollThingChange::objects_changed)) {
        return;
    }
    clear_change(RollThingChange::pose_applied);
    mark_changed(RollThingChange::render_pending);
}

void RollThing::animate() {
    if (has_changed(RollThingChange::pose_applied)) {
        update_object_frames();
    }
    update_harness_animation();
    if ((change_flags & (RollThingChange::pose_applied | RollThingChange::objects_changed)) == RollThingChange{}) {
        return;
    }
    clear_change(RollThingChange::pose_applied);
    mark_changed(RollThingChange::render_pending);
}
}
