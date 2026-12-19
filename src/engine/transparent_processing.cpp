#include "engine/transparent_processing.hpp"

#include "engine/allege.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/dynamic_bit_set.hpp"
#include "engine/engine.hpp"
#include "engine/event.hpp"
#include "engine/game_object.hpp"
#include "engine/light_find_visitor.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/obb_intersection_object.hpp"
#include "engine/octree.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_queue_slot.hpp"
#include "engine/render_state_cache_entry.hpp"
#include "engine/render_view.hpp"
#include "engine/semaphore.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/shadow_reset.hpp"
#include "engine/spin_lock.hpp"
#include "engine/transparent_batch.hpp"
#include "engine/transparent_entry.hpp"
#include "engine/transparent_queue.hpp"
#include "engine/vector.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/vertex_input_layout.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>

namespace engine {
namespace {
std::uint64_t render_state_cache_size = 0;
constexpr std::uint8_t submit_command = 1;
constexpr std::uint8_t finish_command = 2;
constexpr std::uint8_t first_sort_command = 3;
constexpr std::uint8_t last_sort_command = 5;
constexpr std::size_t VERTICES_PER_BATCH_ITEM = 4;

struct WorkerState {
    std::int32_t bit_set_index = -1;
    std::int32_t cache_index = -1;
    GameObject const* object = nullptr;

    void select_cache_entry(Shader const* shader, std::int32_t wanted_bit_set_index, float factor, bool reusable);
    void process_indexed_entry(TransparentEntry const& entry);
    void process_batch_entry(TransparentEntry const& entry);
};

DynamicBitSet& acquire_bit_set(std::int32_t index) {
    auto& list = registered_render_state_bit_sets();
    if (std::cmp_equal(list.size(), index)) {
        list.emplace_back();
    }
    return list[static_cast<std::size_t>(index)];
}

std::int32_t register_bit_set(DynamicBitSet const& bit_set, std::int32_t index) {
    auto& list = registered_render_state_bit_sets();
    for (std::int32_t position = 0; position < index; ++position) {
        if (list[static_cast<std::size_t>(position)].equals(bit_set)) {
            return position;
        }
    }
    registered_bit_set_count = index + 1;
    return index;
}

void mask_with_enabled_switches(DynamicBitSet& bit_set) {
    auto const& switches = render_state_switch_bits();
    auto const switch_words = (switches.bit_count + 63) >> 6;
    auto const own_words = (bit_set.bit_count + 63) >> 6;
    if (own_words > switch_words) {
        std::memset(bit_set.words + switch_words, 0, static_cast<std::size_t>(own_words - switch_words) * sizeof(std::uint64_t));
    }
    auto const shared_words = own_words > switch_words ? switch_words : own_words;
    for (std::uint32_t index = 0; index != shared_words; ++index) {
        bit_set.words[index] &= switches.words[index];
    }
}

void collect_affecting_lights(GameObject const& object, DynamicBitSet& bit_set) {
    if (has_flag(object.flags, GameObjectFlag::unaffected_by_lights)) {
        return;
    }
    auto* const octree = light_octree_storage().get();
    if (octree == nullptr) {
        return;
    }
    OBBIntersectionObject const volume(&object.bounding_box);
    LightFindVisitor visitor(&object.bounding_box, &bit_set);
    octree->root->visit(&volume, false, &visitor);
}

std::int32_t bit_set_index_for_object(GameObject const* object) {
    auto const index = registered_bit_set_count;
    auto& slot = acquire_bit_set(index);
    if (object == nullptr) {
        std::fill_n(slot.words, slot.word_count(), 0);
    } else {
        slot.assign(object->engine_state_bits);
        mask_with_enabled_switches(slot);
        collect_affecting_lights(*object, slot);
    }
    return register_bit_set(slot, index);
}

void WorkerState::select_cache_entry(Shader const* shader, std::int32_t wanted_bit_set_index, float factor, bool reusable) {
    auto& cache = render_state_cache();
    if (reusable && cache_index >= 0) {
        auto const& current = cache[cache_index];
        if (current.shader == shader && current.bit_set_index == wanted_bit_set_index && current.factor == factor) {
            return;
        }
    }
    auto const count = render_state_cache_count;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const& candidate = cache[index];
        if (candidate.shader == shader && candidate.bit_set_index == wanted_bit_set_index && candidate.factor == factor) {
            cache_index = index;
            return;
        }
    }
    if (render_state_cache_size == static_cast<std::uint64_t>(static_cast<std::int64_t>(count))) {
        ++render_state_cache_size;
        cache.emplace_back();
    }
    cache[count] = {.shader = shader, .bit_set_index = wanted_bit_set_index, .factor = factor};
    render_state_cache_count = count + 1;
    cache_index = count;
}

}

namespace {

Vector3<float> const& vertex_position(std::byte const* positions, std::uint16_t index, std::uint16_t stride) {
    return *reinterpret_cast<Vector3<float> const*>(positions + std::size_t{index} * stride);
}

Vector4<float> const& vertex_weights(std::byte const* weights, std::uint16_t index, std::uint16_t stride) {
    return *reinterpret_cast<Vector4<float> const*>(weights + std::size_t{index} * stride);
}

}

namespace {

Vector3<float> skin_position(Matrix4x4<float> const& skin, Vector3<float> const& position) {
    auto const x_term = skin.columns[0] * position.x;
    auto const y_term = skin.columns[1] * position.y;
    auto const z_term = skin.columns[2] * position.z;
    auto const lateral = x_term + y_term;
    auto const lifted = skin.columns[3] + z_term;
    auto const skinned = lateral + lifted;
    return {.x = skinned.x, .y = skinned.y, .z = skinned.z};
}

}

struct IndexedGeometry {
    VertexBuffer const* buffer;
    std::byte const* positions;
    std::byte const* weights;
    EntityParameters const* parameters;
};

IndexedGeometry TransparentEntry::indexed_geometry() const {
    auto const* const buffer = layout->vertex_buffer.get();
    auto const position_slot = static_cast<std::int8_t>(buffer->format.position_array);
    IndexedGeometry geometry = {
        .buffer = buffer,
        .positions = buffer->vertices.data() + buffer->array_offsets.data()[position_slot],
        .weights = nullptr,
        .parameters = nullptr,
    };
    if (!has_flag(flags, ShaderFlag::skinned)) {
        return geometry;
    }
    ASSERT(buffer->format.skinning_weights_array != 0xff);
    geometry.parameters = parameters;
    ASSERT(geometry.parameters != nullptr);
    auto const weights_slot = static_cast<std::int8_t>(buffer->format.skinning_weights_array);
    geometry.weights = buffer->vertices.data() + buffer->array_offsets.data()[weights_slot];
    return geometry;
}

namespace {

void fill_six_index_item(TransparentQueueItem& item, TransparentEntry const& entry, IndexedGeometry const& geometry,
                         std::uint16_t const* indices) {
    Vector3<float> accumulated;
    for (std::size_t position = 0; position != item.indexed_source.indices.size(); ++position) {
        auto const index = indices[position];
        item.indexed_source.indices[position] = index;
        auto const& point = vertex_position(geometry.positions, index, geometry.buffer->stride);
        accumulated = position == 0 ? point : point + accumulated;
    }
    item.index_count = 6;
    auto const center = accumulated * (1.0f / 6.0f);
    item.depth = squared_length(xyz(transformed_homogeneous_point(entry.transform, center)));
}

}

bool TransparentQueueItem::fill_triangle_item(TransparentEntry const& entry, IndexedGeometry const& geometry,
                                              std::uint16_t const* indices) {
    std::array<Vector4<float>, 3> points;
    for (std::size_t corner = 0; corner != points.size(); ++corner) {
        auto const index = indices[corner];
        indexed_source.indices[corner] = index;
        auto position = vertex_position(geometry.positions, index, geometry.buffer->stride);
        if (has_flag(entry.flags, ShaderFlag::skinned)) {
            auto const skin = geometry.parameters->skin_matrix(vertex_weights(geometry.weights, index, geometry.buffer->stride));
            position = skin_position(skin, position);
        }
        points[corner] = transformed_homogeneous_point(entry.transform, position);
    }
    if (!has_flag(entry.flags, ShaderFlag::unculled)) {
        Plane<float> plane;
        plane.set_from_points(xyz(points[0]), xyz(points[1]), xyz(points[2]), false);
        if (plane.offset < 0) {
            return false;
        }
    }
    index_count = 3;
    auto const sum = points[0] + points[1];
    auto const total = sum + points[2];
    auto const center = total * (1.0f / 3.0f);
    depth = squared_length(xyz(center));
    return true;
}

namespace {

void WorkerState::process_indexed_entry(TransparentEntry const& entry) {
    auto const* const layout = entry.layout;
    auto const* const shader = layout->shader.get();
    auto entry_bit_set_index = bit_set_index;
    auto reusable = true;
    if (entry.object != object) {
        entry_bit_set_index = bit_set_index_for_object(entry.object);
        reusable = entry_bit_set_index == bit_set_index;
        object = entry.object;
    }
    select_cache_entry(shader, entry_bit_set_index, entry.object_factor, reusable);
    bit_set_index = entry_bit_set_index;
    auto const geometry = entry.indexed_geometry();
    auto& queue = transparent_queues()[entry.queue_index];
    auto* item = queue.extend_queue(entry.item_count);
    auto const item_count = static_cast<std::int64_t>(entry.item_count);
    if (item_count == 0) {
        return;
    }
    auto* end = item + item_count;
    auto const* indices = entry.indices;
    while (item != end) {
        item->state_index = cache_index;
        item->indexed_source.layout = layout;
        item->parameters = entry.parameters;
        item->render_state = entry.current_render_state;
        if (has_flag(entry.flags, ShaderFlag::autosprite)) {
            fill_six_index_item(*item, entry, geometry, indices);
            indices += 6;
            ++item;
            continue;
        }
        auto const kept = item->fill_triangle_item(entry, geometry, indices);
        indices += 3;
        if (kept) {
            ++item;
            continue;
        }
        --end;
        --queue.count;
    }
}

void WorkerState::process_batch_entry(TransparentEntry const& entry) {
    auto const* const batch = entry.batch;
    auto entry_bit_set_index = bit_set_index;
    auto reusable = true;
    if (object != nullptr) {
        entry_bit_set_index = bit_set_index_for_object(nullptr);
        reusable = entry_bit_set_index == bit_set_index;
    }
    select_cache_entry(batch->shader, entry_bit_set_index, 1.0f, reusable);
    auto& queue = transparent_queues()[entry.queue_index];
    auto* const items = queue.extend_queue(entry.item_count);
    object = nullptr;
    bit_set_index = entry_bit_set_index;
    auto const item_count = static_cast<std::int64_t>(entry.item_count);
    auto const group_bytes = std::size_t{batch->vertex_stride} * VERTICES_PER_BATCH_ITEM;
    auto const* group = batch->vertex_data.data();
    for (std::int64_t position = 0; position != item_count; ++position, group += group_bytes) {
        auto& item = items[position];
        item.state_index = cache_index;
        item.index_count = 0;
        item.batch_source.batch = batch;
        item.batch_source.item_index = static_cast<std::uint64_t>(position);
        item.batch_source.flags = batch->flags;
        auto accumulated = *reinterpret_cast<Vector3<float> const*>(group);
        for (std::size_t vertex = 1; vertex != VERTICES_PER_BATCH_ITEM; ++vertex) {
            accumulated = accumulated + *reinterpret_cast<Vector3<float> const*>(group + vertex * batch->vertex_stride);
        }
        auto const center = accumulated * 0.25f;
        item.depth = squared_length(xyz(transformed_homogeneous_point(entry.transform, center)));
    }
}

void initialize_submission(WorkerState& state) {
    if (render_state_cache_count != 0 && state.bit_set_index != -1) {
        return;
    }
    state.bit_set_index = bit_set_index_for_object(nullptr);
    state.object = nullptr;
    state.cache_index = -1;
}

void process_submission(WorkerState& state, std::uint8_t slot_index) {
    initialize_submission(state);
    auto& slot = render_queue_slots()[slot_index];
    for (auto const& entry : slot.entries) {
        if (entry.type == TransparentEntryType::batch) {
            state.process_batch_entry(entry);
        } else {
            state.process_indexed_entry(entry);
        }
    }
    slot.entries.clear();
    std::atomic_ref{slot.in_flight}.store(false, std::memory_order_release);
    render_queue_pending().fetch_add(-1);
}

void sort_queue(std::uint8_t command_type) {
    auto& queue = transparent_queues()[command_type - first_sort_command];
    queue.sort();
    std::atomic_ref{queue.sorted}.store(true, std::memory_order_release);
    render_queue_pending().fetch_add(-1);
}
}

void run_transparent_processing_worker() {
    auto& lock = render_queue_lock();
    auto& semaphore = render_queue_semaphore();
    auto& commands = render_queue_commands();
    WorkerState state;
    semaphore.wait();
    lock.lock();
    for (;;) {
        ASSERT(!commands.empty());
        auto const command = commands.front();
        commands.pop_front();
        lock.unlock();
        if (command.type == submit_command) {
            process_submission(state, command.argument);
        } else if (command.type == finish_command) {
            render_queue_pending().fetch_add(-1);
            render_queue_finished_event().signal();
        } else if (command.type >= first_sort_command && command.type <= last_sort_command) {
            sort_queue(command.type);
        } else {
            render_queue_pending().fetch_add(-1);
            return;
        }
        semaphore.wait();
        lock.lock();
    }
}
}
