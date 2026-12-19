#include "engine/game_object.hpp"

#include "engine/allege.hpp"
#include "engine/collision_box.hpp"
#include "engine/collision_mesh.hpp"
#include "engine/ray.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/engine_option.hpp"
#include "engine/entity.hpp"
#include "engine/entity_extra_data.hpp"
#include "engine/entity_message_delegate_interface.hpp"
#include "engine/entity_message_get_entity_video_tex.hpp"
#include "engine/game_object_message.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/graph_tools.hpp"
#include "engine/intersection.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/light.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/object_angle_states.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/octree.hpp"
#include "engine/octree_iterator.hpp"
#include "engine/plane.hpp"
#include "engine/program_environment.hpp"
#include "engine/ray_intersection.hpp"
#include "engine/ref_object.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_context_acquisition.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_query.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/spin_lock.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/texture.hpp"
#include "engine/video_stream.hpp"
#include "engine/view_state.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine {
void GameObject::set_world(Matrix4x3rm<float> const& matrix, bool uniform_scale) {
    if (!(matrix != world)) {
        return;
    }
    auto const frame = rendered_frame_count();
    if (frame != static_cast<std::uint32_t>(world_frame)) {
        previous_world = world;
        world_frame = static_cast<std::int32_t>(frame);
    }
    world = matrix;
    if (matrix.is_identity()) {
        inverse_world = Matrix4x3rm<float>::identity();
        inverse_world_valid.store(true, std::memory_order_release);
        flags |= GameObjectFlag::identity_world | GameObjectFlag::uniform_scale | GameObjectFlag::world_changed;
        return;
    }
    auto uniform = uniform_scale;
    if (!uniform) {
        auto const& rows = matrix.rows;
        auto const minimum = std::numeric_limits<float>::min();
        auto const scale_x = std::fabs(rows[0][0] * rows[0][0] + rows[1][0] * rows[1][0] + rows[2][0] * rows[2][0]);
        if (!(scale_x < minimum)) {
            auto const scale_y = std::fabs(rows[0][1] * rows[0][1] + rows[1][1] * rows[1][1] + rows[2][1] * rows[2][1]);
            if (!(scale_y < minimum)) {
                auto const scale_z = std::fabs(rows[0][2] * rows[0][2] + rows[1][2] * rows[1][2] + rows[2][2] * rows[2][2]);
                auto const tolerance = (scale_x + scale_y + scale_z) * 0.001f;
                uniform = !(scale_z < minimum) && !(std::fabs(scale_x - scale_y) > tolerance) && !(std::fabs(scale_x - scale_z) > tolerance) &&
                          !(std::fabs(scale_y - scale_z) > tolerance);
            }
        }
    }
    inverse_world_valid.store(false, std::memory_order_release);
    flags = with_flag(flags & ~(GameObjectFlag::identity_world | GameObjectFlag::uniform_scale), GameObjectFlag::uniform_scale, uniform) | GameObjectFlag::world_changed;
}

std::int32_t GameObject::select_level_of_detail(ViewState const&) const {
    return 0;
}

void GameObject::collect_visible(ViewState const& view, std::uint32_t plane_mask, VisibleObjectList& items) const {
    if ((render_layers & view.render_layer_mask) == 0) {
        return;
    }
    if (!has_flag(flags, GameObjectFlag::renderable) && (!has_flag(flags, GameObjectFlag::visible_children) || first_child == nullptr)) {
        return;
    }
    auto remaining_planes = plane_mask;
    if (remaining_planes != 0 && !view.intersects_oriented_box(bounding_box, remaining_planes)) {
        return;
    }
    auto const level_of_detail = select_level_of_detail(view);
    if (level_of_detail != -1) {
        items.push_back({.object = this, .level_of_detail = level_of_detail});
    }
    if (!has_flag(flags, GameObjectFlag::visible_children)) {
        return;
    }
    for (auto const* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        child->collect_visible(view, remaining_planes, items);
    }
}

void GameObject::render_visible(ViewState const& view, std::uint32_t plane_mask) {
    if ((render_layers & view.render_layer_mask) == 0) {
        return;
    }
    if (!has_flag(flags, GameObjectFlag::renderable) && (!has_flag(flags, GameObjectFlag::visible_children) || first_child == nullptr)) {
        return;
    }
    auto remaining_planes = plane_mask;
    if (remaining_planes != 0 && !view.intersects_oriented_box(bounding_box, remaining_planes)) {
        return;
    }
    auto const level_of_detail = select_level_of_detail(view);
    if (level_of_detail != -1) {
        render(&view, level_of_detail);
    }
    if (!has_flag(flags, GameObjectFlag::visible_children)) {
        return;
    }
    for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        child->render_visible(view, remaining_planes);
    }
}

void GameObject::set_hidden(bool hidden) {
    auto const current_flags = flags;
    if (hidden == has_flag(current_flags, GameObjectFlag::hidden)) {
        return;
    }
    flags = with_flag(current_flags, GameObjectFlag::hidden, hidden);
    auto const layers = hidden ? 0 : requested_render_layers;
    if (layers == render_layers) {
        return;
    }
    render_layers = layers;
    world_frame = static_cast<std::int32_t>(rendered_frame_count());
}

void GameObject::apply_render_layers() {
    auto const layers = !has_flag(flags, GameObjectFlag::hidden) ? requested_render_layers : 0;
    if (layers == render_layers) {
        return;
    }
    render_layers = layers;
    world_frame = static_cast<std::int32_t>(rendered_frame_count());
}

void GameObject::set_render_layers(std::uint32_t layers) {
    if (requested_render_layers != layers) {
        requested_render_layers = layers;
        auto const effective = !has_flag(flags, GameObjectFlag::hidden) ? layers : 0;
        if (effective != render_layers) {
            render_layers = effective;
            world_frame = static_cast<std::int32_t>(rendered_frame_count());
        }
    }
    for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        child->set_render_layers(layers);
    }
}

void GameObject::set_sky_light_factor(float factor, bool recursive) {
    sky_light_factor = factor > 0 ? std::fmin(factor, 1.0f) : 0.0f;
    if (!recursive) {
        return;
    }
    for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        child->set_sky_light_factor(factor, true);
    }
}

std::uint32_t GameObject::slot_parameter(std::uint32_t index) const {
    if (index > 3 || slot_storage.empty() || slot_storage.front().key != 0) {
        return 0;
    }
    return slot_storage.front().integers[index];
}

AxisAlignedBoundingBox GameObject::enclosing_axis_aligned_box() const {
    if (has_flag(flags, GameObjectFlag::axis_aligned_bounds)) {
        return axis_aligned_bounding_box();
    }
    AxisAlignedBoundingBox bounds;
    bounds.set_from_oriented_box(bounding_box);
    return bounds;
}

bool GameObject::inverse_world_ready() const {
    return inverse_world_valid.load(std::memory_order_acquire);
}

void GameObject::update_inverse_world() const {
    auto& lock = inverse_world_locks()[entity_id & 0x1f];
    lock.lock();
    auto const current_flags = flags;
    if (has_flag(current_flags, GameObjectFlag::identity_world)) {
        inverse_world = world;
    } else if (has_flag(current_flags, GameObjectFlag::uniform_scale)) {
        world.invert_similarity_into(inverse_world);
    } else {
        world.invert_affine_into(inverse_world);
    }
    inverse_world_valid.store(true, std::memory_order_release);
    lock.unlock();
}

bool GameObject::custom_parameter(std::uint32_t index, Vector4<float>& value) const {
    if (index > 15) {
        return false;
    }
    auto const* parameters = custom_parameters.get();
    if (parameters == nullptr || parameters->defined[index] == 0) {
        return false;
    }
    value = parameters->values[index];
    return true;
}

GameObjectCustomParameters* GameObject::create_custom_parameters() {
    custom_parameters = std::make_unique<GameObjectCustomParameters>();
    custom_parameters->values.fill({.x = -1, .y = -1, .z = -1, .w = -1});
    return custom_parameters.get();
}

void GameObject::set_custom_parameter(std::uint32_t index, Vector4<float> const& value) {
    if (index > 15) {
        return;
    }
    auto* parameters = custom_parameters.get();
    if (parameters == nullptr) {
        parameters = create_custom_parameters();
    }
    parameters->values[index] = value;
    parameters->defined[index] = 1;
}

void GameObject::set_rotation_angle(float angle) {
    auto* parameters = custom_parameters.get();
    if (parameters == nullptr) {
        if (angle == 0.0f) {
            return;
        }
        parameters = create_custom_parameters();
    }
    parameters->rotation_angle = angle;
}

void GameObject::set_animation_frame(std::uint32_t frame) {
    auto* parameters = custom_parameters.get();
    if (parameters == nullptr) {
        if (frame == 0) {
            return;
        }
        parameters = create_custom_parameters();
    }
    parameters->animation_frame = frame;
}

float GameObject::rotation_angle() const {
    if (custom_parameters == nullptr) {
        return 0;
    }
    return custom_parameters->rotation_angle;
}

std::uint32_t GameObject::animation_frame() const {
    if (custom_parameters == nullptr) {
        return 0;
    }
    return custom_parameters->animation_frame;
}

namespace {
constexpr std::uint32_t slot_parameters_flag = 0x20000;

}

GameObjectSlot const* GameObject::find_slot_parameters(std::uint32_t slot) const {
    auto const key = slot | slot_parameters_flag;
    auto const found = std::ranges::lower_bound(slot_storage, key, {}, &GameObjectSlot::key);
    if (found == slot_storage.end() || key < found->key) {
        return nullptr;
    }
    return &*found;
}

GameObjectSlot& GameObject::slot_for(std::uint32_t key) {
    auto const position = std::ranges::lower_bound(slot_storage, key, {}, &GameObjectSlot::key);
    if (position != slot_storage.end() && !(key < position->key)) {
        return *position;
    }
    return *slot_storage.insert(position, GameObjectSlot{.key = key});
}

bool GameObject::slot_integers(std::uint32_t slot, std::array<std::uint32_t, 4>& values) const {
    auto const* const found = find_slot_parameters(slot);
    if (found == nullptr) {
        return false;
    }
    values = found->integers;
    return true;
}

bool GameObject::slot_floats(std::uint32_t slot, std::array<float, 4>& values) const {
    auto const* const found = find_slot_parameters(slot);
    if (found == nullptr) {
        return false;
    }
    values = found->floats;
    return true;
}
}

namespace engine {
void GameObject::root_translation(Vector3<float>& translation) const {
    auto const* root = this;
    while (root->parent_object != nullptr) {
        root = root->parent_object;
    }
    translation.x = root->world.rows[0][3];
    translation.y = root->world.rows[1][3];
    translation.z = root->world.rows[2][3];
}
}

namespace engine {
bool GameObject::passes_occlusion(SoftwareOcclusionState* state) const {
    auto const axis_aligned_box = axis_aligned_bounding_box();
    auto const visible = has_flag(flags, GameObjectFlag::axis_aligned_bounds) ? state->test_box(&axis_aligned_box)
                                                                         : state->test_oriented_box(&bounding_box);
    auto const slot = state->visibility_slot;
    if (slot < 0) {
        return visible;
    }
    auto const handle = EntityExtraDataSlot{.index = static_cast<std::uint32_t>(slot)};
    auto* const last_visible_frame = entity_extra_data(&handle, entity_id);
    auto const frame = state->frame_number;
    if (visible) {
        *last_visible_frame = frame;
        return true;
    }
    return frame - *last_visible_frame < 4;
}

void GameObject::collect_occlusion_objects(ViewState const& view, std::uint32_t plane_mask, SoftwareOcclusionState* state) const {
    if ((render_layers & view.render_layer_mask) == 0) {
        return;
    }
    if (!has_flag(flags, GameObjectFlag::renderable) && (!has_flag(flags, GameObjectFlag::visible_children) || first_child == nullptr)) {
        return;
    }
    auto remaining_planes = plane_mask;
    if (remaining_planes != 0 && !view.intersects_oriented_box(bounding_box, remaining_planes)) {
        return;
    }
    auto const level_of_detail = select_level_of_detail(view);
    if (level_of_detail != -1) {
        if (!passes_occlusion(state)) {
            return;
        }
        state->add_object_to_render(this, level_of_detail);
    }
    if (!has_flag(flags, GameObjectFlag::visible_children)) {
        return;
    }
    for (auto const* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        child->collect_occlusion_objects(view, remaining_planes, state);
    }
}

std::uint64_t GameObject::state_bit_mask(std::uint32_t bit) {
    return std::uint64_t{1} << (bit & 63);
}

void GameObject::enable_engine_state_bit(std::uint32_t bit) {
    if (engine_state_bits.bit_count <= bit) {
        engine_state_bits.resize(bit + 1);
    }
    engine_state_bits.words[bit >> 6] |= state_bit_mask(bit);
}

void GameObject::disable_engine_state_bit(std::uint32_t bit) {
    if (engine_state_bits.bit_count <= bit) {
        return;
    }
    engine_state_bits.words[bit >> 6] &= ~state_bit_mask(bit);
}

void GameObject::set_engine_state_bit(std::uint32_t bit, bool value, bool recursive) {
    if (value) {
        enable_engine_state_bit(bit);
    } else {
        disable_engine_state_bit(bit);
    }
    if (!recursive) {
        return;
    }
    for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        child->set_engine_state_bit(bit, value, true);
    }
}

void GameObject::clear_engine_state_bits() {
    std::fill_n(engine_state_bits.words, engine_state_bits.word_count(), 0);
}

Octree* GameObject::query_octree() const {
    if (octree_node == nullptr) {
        return nullptr;
    }
    return octree_node->octree;
}

void GameObject::reset_extra_data_states(bool recursive) {
    if (extra_data_states != nullptr) {
        for (auto& entry : extra_data_states->entries) {
            entry.current_level = -1;
        }
    }
    if (!recursive) {
        return;
    }
    for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        child->reset_extra_data_states(true);
    }
}

namespace {

LevelOfDetailFadeEntry unset_fade_entry() {
    return {.frame = UINT32_MAX,
            .fade = 0,
            .current_level = -1,
            .target_level = UINT8_MAX,
            .key = 0};
}
}

LevelOfDetailFadeEntry* find_level_of_detail_fade_entry(std::unique_ptr<GameObjectExtraDataStates>& states, std::uint16_t key) {
    if (states == nullptr) {
        states = std::make_unique<GameObjectExtraDataStates>();
    }
    auto& entries = states->entries;
    for (std::size_t index = 0; index != entries.size(); ++index) {
        if (entries[index].key != key) {
            continue;
        }
        if (index == 0) {
            return entries.data();
        }
        auto const found = entries[index];
        for (auto shifted = index; shifted != 0; --shifted) {
            entries[shifted] = entries[shifted - 1];
        }
        entries[0] = found;
        return entries.data();
    }
    auto created = unset_fade_entry();
    created.key = key;
    entries.insert(entries.begin(), created);
    return entries.data();
}

void update_level_of_detail_fade_entry(LevelOfDetailFadeRequest* request, LevelOfDetailFadeEntry* entry) {
    auto const current = static_cast<std::int32_t>(entry->current_level);
    auto const frame = request->frame;
    if (current == -1) {
        entry->current_level = static_cast<std::int8_t>(request->level);
        entry->target_level = request->level;
        entry->fade = 0;
        entry->frame = frame;
    } else if (entry->frame != frame) {
        auto const level = static_cast<std::int32_t>(static_cast<std::int8_t>(request->level));
        if (entry->frame + 1 != frame) {
            entry->current_level = static_cast<std::int8_t>(level);
            entry->target_level = static_cast<std::uint8_t>(level);
            entry->fade = 0;
        } else if (current != level) {
            auto const skipped = level < current && level + 1 == current && request->reverse_fade_only;
            if (!skipped) {
                if (entry->target_level == static_cast<std::uint8_t>(level)) {
                    entry->target_level = static_cast<std::uint8_t>(current);
                    entry->current_level = static_cast<std::int8_t>(level);
                    entry->fade = 1.0f - entry->fade;
                } else {
                    if (entry->fade <= 0.5f) {
                        entry->target_level = static_cast<std::uint8_t>(current);
                    }
                    entry->fade = 1.0f;
                    entry->current_level = static_cast<std::int8_t>(level);
                }
            }
        }
        entry->frame = frame;
    }
    request->entry_frame = entry->frame;
    request->fade = entry->fade;
    request->current_level = entry->current_level;
    request->target_level = entry->target_level;
    request->key = entry->key;
}

bool GameObject::advance_level_of_detail_fade(float seconds) {
    if (!level_of_detail_fade_registered) {
        return false;
    }
    auto active = false;
    if (extra_data_states != nullptr) {
        for (auto& entry : extra_data_states->entries) {
            if (static_cast<std::uint8_t>(entry.current_level) == UINT8_MAX || entry.fade == 0) {
                continue;
            }
            entry.fade = entry.fade - seconds * 1.5f;
            if (entry.fade <= 0.0f) {
                entry.fade = 0;
                entry.target_level = static_cast<std::uint8_t>(entry.current_level);
            }
            active = true;
        }
    }
    if (angle_states != nullptr) {
        for (auto& entry : angle_states->entries) {
            if (static_cast<std::uint8_t>(entry.current_index) == UINT8_MAX || entry.blend == 0) {
                continue;
            }
            entry.blend = entry.blend - (seconds + seconds);
            if (entry.blend <= 0.0f) {
                entry.blend = 0;
                entry.previous_index = entry.current_index;
            }
            active = true;
        }
    }
    if (active) {
        return false;
    }
    level_of_detail_fade_registered = false;
    return true;
}

bool GameObject::update_level_of_detail_fade(LevelOfDetailFadeRequest* request) {
    auto* const entry = find_level_of_detail_fade_entry(extra_data_states, request->key);
    update_level_of_detail_fade_entry(request, entry);
    if (entry->fade == 0) {
        return true;
    }
    if (level_of_detail_fade_registered) {
        return true;
    }
    level_of_detail_fade_registered = true;
    register_level_of_detail_fade(this);
    return true;
}

void GameObject::update_bounds() {
    std::vector<Vector3<float>> points;
    auto const initial_flags = flags;
    if (has_flag(initial_flags, GameObjectFlag::renderable)) {
        if (has_flag(initial_flags, GameObjectFlag::local_bounds_dirty)) {
            flags = initial_flags & ~GameObjectFlag::local_bounds_dirty;
            compute_local_bounding_box(&local_bounding_box);
        }
        bounding_box = local_bounding_box;
    }
    auto* child = first_child.get();
    if (child != nullptr && has_flag(flags, GameObjectFlag::visible_children)) {
        if (!has_flag(initial_flags, GameObjectFlag::renderable)) {
            bounding_box = child->bounding_box;
        } else {
            child->bounding_box.append_corners(points);
        }
        for (child = child->next_sibling.get(); child != nullptr; child = child->next_sibling.get()) {
            child->bounding_box.append_corners(points);
        }
    } else if (!has_flag(initial_flags, GameObjectFlag::renderable)) {
        bounding_box = {.center = {.x = world.rows[0][3], .y = world.rows[1][3], .z = world.rows[2][3]}};
    }
    if (!points.empty()) {
        bounding_box.append_corners(points);
        auto* const elements = points.data();
        GraphTools::VectorGetVertexPosAt<Vector3<float>*> const source(&elements);
        GraphTools::fit_oriented_box(bounding_box, points.size(), source, nullptr);
    }
    auto const& axes = bounding_box.axes;
    auto const identity_axes = axes[0].x == 1 && axes[0].y == 0 && axes[0].z == 0 && axes[1].x == 0 && axes[1].y == 1 && axes[1].z == 0 && axes[2].x == 0 &&
                               axes[2].y == 0 && axes[2].z == 1;
    flags = with_flag(flags, GameObjectFlag::axis_aligned_bounds, identity_axes);
}

void GameObject::set_flags(GameObjectFlag const& replacement) {
    if (replacement == flags) {
        return;
    }
    auto const octree_changes = has_flag(replacement, GameObjectFlag::secondary_octree) != has_flag(flags, GameObjectFlag::secondary_octree);
    ASSERT(!octree_changes || query_octree() == nullptr);
    flags = replacement;
}

GameObjectFlags GameObject::update_hierarchy(bool notify, bool deferred, std::int32_t bucket) {
    auto accumulated = flags;
    GameObjectFlags result{accumulated};
    if (first_child != nullptr) {
        if (has_flag(accumulated, GameObjectFlag::visible_children)) {
            for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
                accumulated |= child->update_hierarchy(notify, deferred, bucket).bits;
                result.bits = accumulated;
            }
        } else {
            for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
                child->update_hierarchy(notify, deferred, bucket);
            }
        }
    }
    if (!has_flag(accumulated, GameObjectFlag::world_changed)) {
        return result;
    }
    update_bounds();
    auto const previous = flags;
    flags = previous & ~GameObjectFlag::world_changed;
    if (octree_node != nullptr) {
        if (!deferred) {
            if (auto* octree = octree_node->octree; octree != nullptr) {
                octree->reintegrate(this);
            }
        } else if (!has_flag(previous, GameObjectFlag::deferred_update)) {
            flags = (previous & ~GameObjectFlag::world_changed) | GameObjectFlag::deferred_update;
            auto const slot = static_cast<std::uint32_t>(bucket) & 0x1f;
            auto& lock = deferred_update_locks()[slot];
            lock.lock();
            deferred_update_queues()[slot].push_back(IntrusivePointer<GameObject>::retained(this));
            lock.unlock();
        }
    }
    if (notify && has_flag(flags, GameObjectFlag::receives_light_state_bits)) {
        refresh_light_state_bits(false);
    }
    return result;
}

void GameObject::render(ViewState const*, std::int32_t) {
}

void GameObject::set_has_parts(bool has_parts) {
    flags = with_flag(flags, GameObjectFlag::has_parts, has_parts);
}

void GameObject::set_affected_by_lights(bool affected) {
    if (!has_flag(flags, GameObjectFlag::unaffected_by_lights) == affected) {
        return;
    }
    flags = with_flag(flags, GameObjectFlag::unaffected_by_lights, !affected);
    assign_light_state_bits();
}

void GameObject::set_uses_light_state_bits(bool uses) {
    if (uses == has_flag(flags, GameObjectFlag::receives_light_state_bits)) {
        return;
    }
    flags = with_flag(flags, GameObjectFlag::receives_light_state_bits, uses);
    assign_light_state_bits();
}

void set_sky_light_factor_recursively(GameObject* object, float factor) {
    object->set_sky_light_factor(factor, true);
}

void process_deferred_updates() {
    for (std::size_t slot = 0; slot < deferred_update_locks().size(); ++slot) {
        auto& lock = deferred_update_locks()[slot];
        lock.lock();
        auto& queue = deferred_update_queues()[slot];
        for (auto& object : queue) {
            object->flags &= ~GameObjectFlag::deferred_update;
            if (object->octree_node != nullptr && object->octree_node->octree != nullptr) {
                object->octree_node->octree->reintegrate(object.get());
            }
            object.reset();
        }
        queue.clear();
        lock.unlock();
    }
}

GameObject::GameObject(GameObjectFlag const& initial_flags) {
    flags = initial_flags;
    world_frame = 0;
    requested_render_layers = 0xffffffff;
    world = Matrix4x3rm<float>::identity();
    previous_world = Matrix4x3rm<float>::identity();
    inverse_world = Matrix4x3rm<float>::identity();
    inverse_world_valid.store(true, std::memory_order_release);
    auto const initial = flags;
    flags = initial | GameObjectFlag::identity_world | GameObjectFlag::uniform_scale;
    std::uint32_t const layers = has_flag(initial, GameObjectFlag::hidden) ? 0 : 0xffffffff;
    sky_light_factor = 1.0f;
    if (render_layers != layers) {
        render_layers = layers;
        world_frame = static_cast<std::int32_t>(rendered_frame_count());
    }
}

void GameObject::accept(OctreeIterator* visitor) {
    if (visitor->accepts(this)) {
        visitor->apply(this);
    }
    if (!has_flag(flags, GameObjectFlag::visible_children)) {
        return;
    }
    for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        child->accept(visitor);
    }
}

void GameObject::add_to_octree() {
    if (has_flag(flags, GameObjectFlag::excluded_from_octree)) {
        return;
    }
    if (octree_node != nullptr && octree_node->octree != nullptr) {
        return;
    }
    auto* const octree = !has_flag(flags, GameObjectFlag::secondary_octree) ? scene_octree().get() : secondary_octree().get();
    octree->insert(this);
}

void GameObject::remove_from_octree() {
    if (octree_node == nullptr) {
        return;
    }
    auto* const octree = octree_node->octree;
    if (octree == nullptr) {
        return;
    }
    octree->remove(this);
}

void GameObject::on_removed_from_octree(Octree* octree) {
    if (has_flag(flags, GameObjectFlag::visible_children)) {
        notify_removed_from_octree(octree, true);
        return;
    }
    notify_removed_from_octree(octree, false);
    for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        auto* const node = child->octree_node;
        if (node == nullptr || node->octree == nullptr) {
            continue;
        }
        ASSERT(node->octree == octree);
        octree->remove(child);
    }
}

void GameObject::on_inserted_into_octree(Octree* octree) {
    if (has_flag(flags, GameObjectFlag::visible_children)) {
        notify_object_inserted_into_octree(octree, true);
        return;
    }
    for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        auto* const node = child->octree_node;
        if (octree == nullptr) {
            if (node != nullptr && node->octree != nullptr) {
                node->octree->remove(child);
            }
            continue;
        }
        if (node != nullptr) {
            auto* const current = node->octree;
            if (current == octree) {
                continue;
            }
            if (current != nullptr) {
                current->remove(child);
            }
        }
        octree->insert(child);
    }
    notify_object_inserted_into_octree(octree, false);
}

GameObject::~GameObject() {
    ASSERT(next_in_octree_node == nullptr);
    ASSERT(previous_in_octree_node == nullptr);
    if (level_of_detail_fade_registered) {
        level_of_detail_fade_registered = false;
        unregister_level_of_detail_fade();
    }
    while (first_child != nullptr) {
        auto const child = std::move(first_child);
        first_child = std::move(child->next_sibling);
        child->parent_object = nullptr;
    }
}

void const* GameObject::query_interface(void const* IDENTIFIER) const {
    if (IDENTIFIER == game_object_interface_identifier()) {
        return this;
    }
    return BaseObject::query_interface(IDENTIFIER);
}

void GameObject::shrink_to_fit() {
    slot_storage.shrink_to_fit();
}

void GameObject::set_mesh(RefObject* mesh) {
    if (mesh != collision_geometry.get()) {
        collision_geometry = IntrusivePointer<MeshBase>::retained(static_cast<MeshBase*>(mesh));
    }
}

void GameObject::set_entity_message_delegate(EntityMessageDelegateInterface* delegate, bool recursive) {
    entity_message_delegate = delegate;
    if (!recursive) {
        return;
    }
    for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        child->set_entity_message_delegate(delegate, true);
    }
}

void GameObject::reset_local_bounds() {
    flags = (flags & ~bounds_state_flags) | GameObjectFlag::world_changed;
    local_bounding_box = {};
}

void GameObject::add_child(GameObject* child) {
    auto retained = IntrusivePointer<GameObject>::retained(child);
    if (child->parent_object != nullptr) {
        const_cast<GameObject*>(child->parent_object)->remove_child(child);
    }
    if (auto* const octree = child->query_octree(); octree != nullptr) {
        octree->remove(child);
    }
    update_hierarchy(false, false, 0);
    child->update_hierarchy(false, false, 0);
    child->next_sibling = std::move(first_child);
    first_child = std::move(retained);
    child->parent_object = this;
    if (!child->bounding_box.is_inside_box(bounding_box)) {
        flags |= GameObjectFlag::world_changed;
    }
    if (child->octree_node == nullptr || has_flag(child->flags, GameObjectFlag::visible_children)) {
        return;
    }
    if (auto* const octree = child->octree_node->octree; octree != nullptr) {
        octree->insert(child);
    }
}

void GameObject::remove_child(GameObject* child) {
    ASSERT(child->parent_object == this);
    if (child->octree_node != nullptr) {
        if (auto* const octree = child->octree_node->octree; octree != nullptr) {
            octree->remove(child);
        }
    }
    auto* link = &first_child;
    ASSERT(*link != nullptr);
    while (link->get() != child) {
        auto* const current = link->get();
        ASSERT(current->next_sibling != nullptr);
        link = &current->next_sibling;
    }
    auto const removed = std::move(*link);
    *link = std::move(child->next_sibling);
    child->parent_object = nullptr;
    flags |= GameObjectFlag::world_changed;
}

void GameObject::set_slot_parameter(std::uint32_t index, std::uint32_t value) {
    if (index > 3) {
        return;
    }
    slot_for(0).integers[index] = value;
}

void GameObject::set_slot_integers(std::uint32_t slot, std::array<std::uint32_t, 4> const& values) {
    slot_for(slot | slot_parameters_flag).integers = values;
}

void GameObject::set_slot_floats(std::uint32_t slot, std::array<float, 4> const& values) {
    slot_for(slot | slot_parameters_flag).floats = values;
}

namespace {
constexpr std::uint32_t SLOT_TEXTURE_PLANE_COUNT = 3;
constexpr Vector4<float> BOUNDING_BOX_COLOR = {.x = 1.0f, .y = 0.0f, .z = 0.0f,
                                               .w = 1.0f};
}

bool GameObject::handle_message(void* raw_message) {
    auto* const message = static_cast<EntityMessage*>(raw_message);
    if (message->type != GameObjectMessageType::slot_texture) {
        if (parent_object != nullptr && has_flag(flags, GameObjectFlag::parent_message)) {
            if (const_cast<GameObject*>(parent_object)->handle_message(message)) {
                return true;
            }
        }
        if (entity_message_delegate != nullptr) {
            if (entity_message_delegate->on_entity_message(this, message)) {
                return true;
            }
        }
        return Entity::handle_message(message);
    }
    auto* const video_message = static_cast<EntityMessageGetEntityVideoTex*>(message);
    auto const texture_identifier = slot_parameter(video_message->key);
    std::array<std::shared_ptr<Texture>, SLOT_TEXTURE_PLANE_COUNT> textures;
    RendererContextAcquisition const acquisition(Renderer::instance());
    if (texture_identifier == 0 ||
        acquire_video_textures(acquisition.lock.context, static_cast<std::int32_t>(texture_identifier), textures.data(), false) !=
            2) {
        for (auto& texture : textures) {
            texture.reset();
        }
    }
    if (textures[0] == nullptr) {
        textures[0] = blank_luma_video_texture();
    }
    if (textures[1] == nullptr) {
        textures[1] = blank_chroma_video_texture();
    }
    video_message->first_texture = std::static_pointer_cast<Texture const>(textures[0]);
    video_message->second_texture = std::static_pointer_cast<Texture const>(textures[1]);
    video_message->third_texture = std::static_pointer_cast<Texture const>(textures[2]);
    return true;
}

bool GameObject::draw_debug_bounds(ViewState const* view, std::int32_t plane_mask, DebugDrawFlag const* mode, DynamicDraw* draw) {
    auto remaining_planes = static_cast<std::uint32_t>(plane_mask);
    if (!view->intersects_oriented_box(bounding_box, remaining_planes)) {
        return false;
    }
    if (bounding_box.half_extents.x == 0 && bounding_box.half_extents.y == 0 && bounding_box.half_extents.z == 0) {
        return false;
    }
    if (auto* const occlusion = view->occlusion_state; occlusion != nullptr) {
        auto current_flags = flags;
        auto visible = false;
        if (has_flag(current_flags, GameObjectFlag::axis_aligned_bounds)) {
            auto const axis_aligned_box = axis_aligned_bounding_box();
            visible = occlusion->test_box(&axis_aligned_box);
            if (!visible) {
                current_flags = flags;
            }
        }
        if (!visible) {
            if (has_flag(current_flags, GameObjectFlag::axis_aligned_bounds)) {
                return false;
            }
            if (!occlusion->test_oriented_box(&bounding_box)) {
                return false;
            }
        }
    }
    draw_bounding_box(draw, mode);
    if (has_flag(flags, GameObjectFlag::visible_children)) {
        for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
            child->draw_debug_bounds(view, static_cast<std::int32_t>(remaining_planes), mode, draw);
        }
    }
    return true;
}

void GameObject::draw_bounding_box(DynamicDraw* draw, DebugDrawFlag const* mode) {
    if (!has_flag(*mode, DebugDrawFlag::object_bounds)) {
        return;
    }
    draw->float_color = BOUNDING_BOX_COLOR;
    draw->current_color_type = VertexColorFormat::floating_point;
    bounding_box.draw_edges(draw);
}

bool GameObject::intersects_box(OrientedBoundingBox const* box) {
    auto* const collision = collision_geometry.get();
    std::uint32_t hit = 0;
    if (collision != nullptr && box->overlaps(&bounding_box)) {
        if (has_flag(flags, GameObjectFlag::identity_world)) {
            hit = collision->overlaps_box(box) ? 1u : 0u;
        } else {
            if (!inverse_world_valid.load(std::memory_order_acquire)) {
                update_inverse_world();
            }
            auto const local_box = box->transformed(inverse_world);
            hit = collision->overlaps_box(&local_box) ? 1u : 0u;
        }
    }
    if (has_flag(flags, GameObjectFlag::visible_children)) {
        for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
            hit |= child->intersects_box(box) ? 1u : 0u;
        }
    }
    return (hit & 1) != 0;
}

void GameObject::compute_local_bounding_box(OrientedBoundingBox* result) const {
    *result = {.center = {.x = 0, .y = 0, .z = 0},
               .half_extents = {.x = 0, .y = 0, .z = 0},
               .axes = {Vector3<float>{.x = 0, .y = 0, .z = 0}, Vector3<float>{.x = 0, .y = 0, .z = 0}, Vector3<float>{.x = 0, .y = 0, .z = 0}}};
}

bool GameObject::query_frustum(FrustumQuery*) {
    return false;
}

bool GameObject::trace_collision(MeshBase*, Vector3<float> const*, Vector3<float> const*, SceneQueryMode const*, float*, Vector3<float>*,
                                 Plane<float>*, std::int32_t*) {
    return false;
}

std::uint16_t slot_of_name(char const* name) {
    constexpr std::size_t SLOT_LIMIT = 0xfffe;
    std::uint16_t result = UINT16_MAX;
    auto& lock = game_object_lock();
    lock.lock();
    auto& identifiers = game_object_type_identifiers();
    if (auto const found = identifiers.find(std::string_view(name)); found != identifiers.end()) {
        result = found->second;
    } else if (identifiers.size() <= SLOT_LIMIT) {
        result = static_cast<std::uint16_t>(identifiers.size());
        identifiers.emplace(name, result);
    }
    lock.unlock();
    return result;
}

void const* game_object_interface_identifier() {
    static constexpr std::byte IDENTIFIER{};
    return &IDENTIFIER;
}

std::array<SpinLock, 32>& inverse_world_locks() {
    static std::array<SpinLock, 32> locks;
    return locks;
}

std::array<SpinLock, 32>& deferred_update_locks() {
    static std::array<SpinLock, 32> locks;
    return locks;
}

std::array<std::vector<IntrusivePointer<GameObject>>, 32>& deferred_update_queues() {
    static std::array<std::vector<IntrusivePointer<GameObject>>, 32> queues;
    return queues;
}

SpinLock& game_object_lock() {
    static SpinLock lock;
    return lock;
}

std::map<std::string, std::uint16_t, std::less<>>& game_object_type_identifiers() {
    static std::map<std::string, std::uint16_t, std::less<>> identifiers;
    return identifiers;
}

namespace {
constexpr std::uint8_t main_octree_flags = 0x30;

constexpr std::uint8_t octree_kind_flags = 0xc;

constexpr std::uint8_t light_state_octree_kind = 0x8;

bool is_zero_plane(Plane<float> const& plane) {
    return plane.normal.x == 0 && plane.normal.y == 0 && plane.normal.z == 0 && plane.offset == 0;
}
}

void GameObject::refresh_light_state_bits(bool recursive) {
    ASSERT(!in_render || (query_octree()->flags & main_octree_flags) == 0);
    auto const object_flags = flags;
    if (has_flag(object_flags, GameObjectFlag::receives_light_state_bits)) {
        if (!has_flag(object_flags, GameObjectFlag::unaffected_by_lights)) {
            for (auto const& light : registered_lights()) {
                if (light->index != 0xffffffff) {
                    enable_engine_state_bit(light->index);
                }
            }
        }
        auto const* water_cutout = water_cutout_switch.get();
        if (water_cutout != nullptr && static_cast<std::int32_t>(water_cutout->index) >= 0) {
            auto above = false;
            if (!is_zero_plane(water_cutout->plane)) {
                above = bounding_box.side_of_plane(water_cutout->plane) >= 0;
            }
            set_engine_state_bit(water_cutout->index, above, false);
        }
    }
    if (!recursive) {
        return;
    }
    for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        child->refresh_light_state_bits(true);
    }
}

void GameObject::assign_light_state_bits() {
    auto const& lights = registered_lights();
    if (lights.empty()) {
        return;
    }
    auto const receives = (flags & (GameObjectFlag::receives_light_state_bits | GameObjectFlag::unaffected_by_lights)) == GameObjectFlag::receives_light_state_bits;
    for (auto const& light : lights) {
        if (light->index != 0xffffffff) {
            set_engine_state_bit(light->index, receives, false);
        }
    }
}

void GameObject::notify_object_inserted_into_octree(Octree const* octree, bool recursive) {
    if ((octree->flags & octree_kind_flags) != light_state_octree_kind) {
        return;
    }
    ASSERT(!in_render);
    if (!recursive && !has_flag(flags, GameObjectFlag::receives_light_state_bits)) {
        return;
    }
    refresh_light_state_bits(recursive);
}

void GameObject::notify_removed_from_octree(Octree const* octree, bool recursive) {
    ASSERT(!in_render);
    clear_engine_state_bits();
    if (!recursive) {
        return;
    }
    for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        child->notify_removed_from_octree(octree, true);
    }
}

void GameObject::render_tree(ViewState const* view, bool recursive) {
    render_visible(*view, view->active_plane_mask);
    if (!recursive || has_flag(flags, GameObjectFlag::visible_children)) {
        return;
    }
    for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        child->render_tree(view, true);
    }
}

bool GameObject::trace_collision_mesh(MeshBase* collision, Vector3<float> const* origin, Vector3<float> const* direction, SceneQueryMode const* trace_flags,
                                      float* maximum_distance, Vector3<float>* hit_position, Plane<float>* hit_plane, std::int32_t* hit_index) {
    if (!has_flag(flags, GameObjectFlag::has_parts)) {
        return collision->trace_ray_hit(origin, direction, trace_flags, maximum_distance, hit_position, hit_plane, hit_index);
    }
    return trace_collision(collision, origin, direction, trace_flags, maximum_distance, hit_position, hit_plane, hit_index);
}

bool GameObject::intersect_collision(MeshBase* collision, RayIntersection* intersection, Vector3<float> const* origin, Vector3<float> const* direction) {
    if (has_flag(flags, GameObjectFlag::identity_world)) {
        auto const trace_flags = intersection->trace_flags;
        if (!trace_collision_mesh(collision, origin, direction, &trace_flags, &intersection->distance, &intersection->hit_position,
                                  &intersection->hit_plane, &intersection->hit_index)) {
            return false;
        }
        intersection->set_hit_objects(collision, this);
        intersection->hit_world.rows = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}}};
        return true;
    }
    if (!inverse_world_valid.load(std::memory_order_acquire)) {
        update_inverse_world();
    }
    auto const& inverse = inverse_world;
    Vector3<float> local_origin;
    transform_point_matrix4x3rm_dispatched(inverse, *origin, local_origin);
    auto local_direction = inverse.rotate_vector(*direction);
    auto const distance = intersection->distance;
    float local_distance = std::numeric_limits<float>::max();
    if (!(distance >= std::numeric_limits<float>::max())) {
        auto const length = std::sqrt(local_direction.z * local_direction.z + (local_direction.x * local_direction.x + local_direction.y * local_direction.y));
        if (length < small_magnitude_bound) {
            local_direction = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
            local_distance = 0.0f;
        } else {
            auto const inverse_length = 1.0f / length;
            local_direction.x = local_direction.x * inverse_length;
            local_direction.y = local_direction.y * inverse_length;
            local_direction.z = local_direction.z * inverse_length;
            local_distance = propagating_minimum(distance * length, std::numeric_limits<float>::max());
        }
    }
    auto const trace_flags = intersection->trace_flags;
    Vector3<float> local_hit;
    Plane<float> local_plane;
    std::int32_t local_index;
    if (!trace_collision_mesh(collision, &local_origin, &local_direction, &trace_flags, &local_distance, &local_hit, &local_plane, &local_index)) {
        return false;
    }
    Vector3<float> world_hit;
    transform_point_matrix4x3rm_dispatched(world, local_hit, world_hit);
    auto const delta_x = origin->x - world_hit.x;
    auto const delta_y = origin->y - world_hit.y;
    auto const delta_z = origin->z - world_hit.z;
    auto const hit_distance = std::sqrt(delta_z * delta_z + (delta_x * delta_x + delta_y * delta_y));
    if (!(hit_distance < intersection->distance)) {
        return false;
    }
    intersection->distance = hit_distance;
    intersection->hit_position = world_hit;
    intersection->hit_plane = transform_plane(&local_plane, &inverse);
    normalize_plane(&intersection->hit_plane);
    intersection->hit_index = local_index;
    intersection->set_hit_objects(collision, this);
    intersection->hit_world = world;
    return true;
}

bool GameObject::intersect_ray(RayIntersection* intersection, Ray const* ray) {
    if ((render_layers & intersection->layer_mask) == 0) {
        return false;
    }
    auto hit = false;
    if (auto* const collision = collision_geometry.get(); collision != nullptr) {
        if (bounding_box.intersect_segment(intersection->distance, ray->origin, ray->direction)) {
            hit = intersect_collision(collision, intersection, &ray->origin, &ray->direction);
        }
    }
    if (has_flag(flags, GameObjectFlag::visible_children)) {
        for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
            auto const child_hit = child->intersect_ray(intersection, ray);
            hit = child_hit || hit;
        }
    }
    return hit;
}

bool GameObject::intersects_ray(std::uint32_t layer_mask, SceneQueryMode const* trace_flags, Ray const* ray) {
    if ((render_layers & layer_mask) == 0) {
        return false;
    }
    auto hit = false;
    if (auto* const collision = collision_geometry.get(); collision != nullptr && bounding_box.intersect_ray(ray->origin, ray->direction)) {
        auto* const mesh = collision;
        if (has_flag(flags, GameObjectFlag::identity_world)) {
            auto const world_flags = *trace_flags;
            hit = mesh->trace_ray(&ray->origin, &ray->direction, &world_flags);
        } else {
            if (!inverse_world_valid.load(std::memory_order_acquire)) {
                update_inverse_world();
            }
            Vector3<float> local_origin;
            transform_point_matrix4x3rm_dispatched(inverse_world, ray->origin, local_origin);
            auto local_direction = inverse_world.rotate_vector(ray->direction);
            auto const length = std::sqrt(local_direction.z * local_direction.z + (local_direction.x * local_direction.x + local_direction.y * local_direction.y));
            if (length < small_magnitude_bound) {
                local_direction = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
            } else {
                auto const inverse_length = 1.0f / length;
                local_direction.x = local_direction.x * inverse_length;
                local_direction.y = local_direction.y * inverse_length;
                local_direction.z = local_direction.z * inverse_length;
            }
            auto const local_flags = *trace_flags;
            hit = mesh->trace_ray(&local_origin, &local_direction, &local_flags);
        }
    }
    if (has_flag(flags, GameObjectFlag::visible_children)) {
        for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
            auto const child_flags = *trace_flags;
            auto const child_hit = child->intersects_ray(layer_mask, &child_flags, ray);
            hit = child_hit || hit;
        }
    }
    return hit;
}

GameObject const* GameObject::root_object() const {
    auto const* object = this;
    while (object->parent_object != nullptr) {
        object = object->parent_object;
    }
    return object;
}

bool GameObject::find_or_create_angle_state(std::uint64_t view_index, ObjectAngleState* state, ObjectAngleSettings* settings) const {
    auto const* const root = root_object();
    auto* const states = root->angle_states.get();
    if (states == nullptr) {
        return false;
    }
    *settings = states->settings;
    for (auto const& entry : states->entries) {
        if (entry.view_index == static_cast<std::uint32_t>(view_index)) {
            *state = entry;
            return true;
        }
    }
    auto const created = states->entries.insert(states->entries.begin(), ObjectAngleState{.view_index = static_cast<std::uint16_t>(view_index)});
    *state = *created;
    return true;
}

bool GameObject::store_angle_state(ObjectAngleState const* state) const {
    auto const* const root = root_object();
    auto* const states = root->angle_states.get();
    if (states == nullptr || states->entries.empty()) {
        return false;
    }
    auto& entries = states->entries;
    std::size_t found = 0;
    while (entries[found].view_index != state->view_index) {
        ++found;
        if (found == entries.size()) {
            return false;
        }
    }
    entries[found] = *state;
    if (found != 0) {
        auto const saved = *state;
        for (auto index = found; index != 0; --index) {
            entries[index] = entries[index - 1];
        }
        entries[0] = saved;
    }
    if (state->blend == 0.0f) {
        return true;
    }
    if (root->level_of_detail_fade_registered) {
        return true;
    }
    root->level_of_detail_fade_registered = true;
    register_level_of_detail_fade(const_cast<GameObject*>(root));
    return true;
}

void GameObject::visit(IntersectionObject const* bounding_object, bool inside, void* iterator) {
    auto* const visitor = static_cast<OctreeIterator*>(iterator);
    bool object_inside = inside;
    if (has_flag(flags, GameObjectFlag::visible_children)) {
        for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
            child->visit(bounding_object, inside, iterator);
        }
    }
    if (!visitor->accepts(this)) {
        return;
    }
    if (!inside) {
        if (!bounding_object->intersects_oriented_box(&bounding_box, &object_inside)) {
            return;
        }
    }
    visitor->apply(this);
}

bool GameObject::query_box(CollisionBox const* box, Vector3<float> const* direction, SceneQuery* query) const {
    if ((render_layers & query->layer_mask) == 0) {
        return false;
    }
    std::uint32_t hit = 0;
    if (collision_geometry != nullptr) {
        Vector3<float> const stationary;
        if (box->box.sweep_hits_oriented(direction, &bounding_box, &stationary, query->distance)) {
            if (has_flag(flags, GameObjectFlag::identity_world)) {
                query->current_entity_id = static_cast<std::int32_t>(entity_id);
                hit = collision_geometry->query_collision(nullptr, box, direction, query);
                query->current_entity_id = 0;
            } else {
                auto const object_world = world;
                auto const saved_transform = query->transform;
                query->transform = world;
                query->current_entity_id = static_cast<std::int32_t>(entity_id);
                hit = collision_geometry->query_collision(&object_world, box, direction, query);
                query->current_entity_id = 0;
                query->transform = saved_transform;
            }
        }
    }
    if (has_flag(flags, GameObjectFlag::visible_children)) {
        for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
            hit |= child->query_box(box, direction, query) ? 1u : 0u;
        }
    }
    return (hit & 1) != 0;
}

bool GameObject::query_sweep(AlignedSweep const* sweep, SceneQuery* query) const {
    if ((render_layers & query->layer_mask) == 0) {
        return false;
    }
    std::uint32_t hit = 0;
    if (collision_geometry != nullptr) {
        if (sweep->box.sweep_hits_oriented(&sweep->direction, &bounding_box, query->distance)) {
            if (has_flag(flags, GameObjectFlag::identity_world)) {
                query->current_entity_id = static_cast<std::int32_t>(entity_id);
                hit = collision_geometry->query_aligned_collision(nullptr, sweep, query);
                query->current_entity_id = 0;
            } else {
                auto const saved_transform = query->transform;
                query->transform = world;
                query->current_entity_id = static_cast<std::int32_t>(entity_id);
                hit = collision_geometry->query_aligned_collision(&world, sweep, query);
                query->current_entity_id = 0;
                query->transform = saved_transform;
            }
        }
    }
    if (has_flag(flags, GameObjectFlag::visible_children)) {
        for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
            hit |= child->query_sweep(sweep, query) ? 1u : 0u;
        }
    }
    return (hit & 1) != 0;
}
}
