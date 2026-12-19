#include "nolimits/supports.hpp"

#include "engine/allege.hpp"
#include "engine/intersection.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/spin_lock.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/colorable_support_component.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/prefab_support_component.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_beam_nodes_pick_object.hpp"
#include "nolimits/support_handle.hpp"
#include "nolimits/terrain.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
engine::SpinLock& used_beam_numbers_lock() {
    static engine::SpinLock lock;
    return lock;
}

std::vector<std::uint8_t>& used_beam_numbers() {
    static std::vector<std::uint8_t> numbers;
    return numbers;
}

namespace {
constexpr std::size_t MAXIMUM_BEAM_NODE_COUNT = 0x7ffffffe;
constexpr std::uint32_t NODES_CHANGED_CHANGES = 0x4000;
constexpr auto cache_index_flag = static_cast<SupportFlag>(0x40000000);

}

void SupportBeam::create_pick_object() {
    auto* const object = new SupportBeamNodesPickObject;
    object->beam = this;
    pick_object.reset(object);
    auto* const supports = owner_supports;
    if (supports == nullptr) {
        return;
    }
    supports->pick_objects.push_back(pick_object);
}

void erase_pick_object(std::vector<engine::IntrusivePointer<engine::RefObject>>& objects, engine::RefObject* pick) {
    auto const position = std::find_if(objects.begin(), objects.end(), [pick](auto const& object) { return object.get() == pick; });
    if (position == objects.end()) {
        return;
    }
    std::rotate(position, position + 1, objects.end());
    objects.pop_back();
}

SupportBeam::SupportBeam(Supports* supports, SupportNode* start, SupportNode* end, BeamType beam_type, engine::Vector2<float> const* beam_size,
                             SupportFlag const* beam_flags, std::uint32_t color, float beam_roll)
    : owner_supports(supports), start_node(start), end_node(end), size(*beam_size), roll(beam_roll), type(beam_type) {
    flags = *beam_flags;
    color_index = static_cast<std::int32_t>(color);
    auto& lock = used_beam_numbers_lock();
    lock.lock();
    auto& numbers = used_beam_numbers();
    std::uint64_t number = 0;
    try {
        auto const found = std::find(numbers.begin(), numbers.end(), std::uint8_t{0});
        if (found != numbers.end()) {
            number = static_cast<std::uint64_t>(found - numbers.begin());
            *found = 1;
        } else {
            number = numbers.size();
            numbers.push_back(1);
        }
    } catch (...) {
        lock.unlock();
        throw;
    }
    lock.unlock();
    beam_number = number;
}

SupportBeam::~SupportBeam() {
    ASSERT(owner_supports == nullptr);
    if (pick_object != nullptr) {
        static_cast<SupportBeamNodesPickObject*>(pick_object.get())->beam = nullptr;
        pick_object.reset();
    }
    for (auto& node : beam_nodes) {
        node->owner_beam = nullptr;
        node.reset();
    }
    beam_nodes.clear();
    auto const number = beam_number;
    auto& lock = used_beam_numbers_lock();
    lock.lock();
    auto& numbers = used_beam_numbers();
    ASSERT(numbers.size() > number);
    numbers.data()[number] = 0;
    lock.unlock();
}

void SupportBeam::set_prefab_index(std::int32_t index) {
    auto const previous = std::exchange(prefab_index, index);
    if (index == -1 || previous != -1) {
        return;
    }
    if (pick_object == nullptr) {
        return;
    }
    if (owner_supports != nullptr) {
        erase_pick_object(owner_supports->pick_objects, pick_object.get());
    }
    static_cast<SupportBeamNodesPickObject*>(pick_object.get())->beam = nullptr;
    pick_object.reset();
}

void SupportBeam::clear_prefab_index() {
    if (prefab_index == -1) {
        return;
    }
    prefab_index = -1;
    if (beam_nodes.empty()) {
        return;
    }
    if (pick_object != nullptr) {
        return;
    }
    create_pick_object();
}

void SupportBeam::set_owner_supports(Supports* supports) {
    auto* const previous_owner = owner_supports;
    if (previous_owner == supports) {
        return;
    }
    if (pick_object != nullptr) {
        if (previous_owner != nullptr) {
            erase_pick_object(previous_owner->pick_objects, pick_object.get());
        }
        if (supports != nullptr) {
            supports->pick_objects.push_back(pick_object);
        }
    }
    owner_supports = supports;
}

void SupportBeam::insert_beam_node(std::int32_t index, std::unique_ptr<SupportBeamNode> node) {
    auto const count = beam_nodes.size();
    ASSERT(index >= 0 && count >= static_cast<std::uint32_t>(index));
    ASSERT(count < MAXIMUM_BEAM_NODE_COUNT);
    ASSERT(node->owner_beam == nullptr);
    node->owner_beam = this;
    beam_nodes.insert(beam_nodes.begin() + static_cast<std::uint32_t>(index), std::move(node));
    if (prefab_index != -1) {
        return;
    }
    if (owner_supports != nullptr && owner_supports->coaster != nullptr) {
        std::uint32_t const changes = NODES_CHANGED_CHANGES;
        owner_supports->coaster->add_changes(changes);
    }
    if (pick_object != nullptr) {
        return;
    }
    create_pick_object();
}

std::unique_ptr<SupportBeamNode> SupportBeam::remove_beam_node_at(std::int32_t index) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, beam_nodes.size());
    auto node = std::move(beam_nodes[position]);
    node->owner_beam = nullptr;
    beam_nodes.erase(beam_nodes.begin() + static_cast<std::ptrdiff_t>(position));
    if (prefab_index != -1) {
        return node;
    }
    if (pick_object != nullptr && beam_nodes.empty()) {
        auto* const owner = owner_supports;
        ASSERT(owner != nullptr);
        erase_pick_object(owner->pick_objects, pick_object.get());
        static_cast<SupportBeamNodesPickObject*>(pick_object.get())->beam = nullptr;
        pick_object.reset();
    }
    if (owner_supports != nullptr && owner_supports->coaster != nullptr) {
        std::uint32_t const changes = NODES_CHANGED_CHANGES;
        owner_supports->coaster->add_changes(changes);
    }
    return node;
}

void SupportBeam::delete_beam_node_at(std::int32_t index) {
    remove_beam_node_at(index);
}

std::int32_t SupportBeam::add_beam_node(float relative_position, BeamNodeType node_type) {
    auto const count = beam_nodes.size();
    ASSERT(count < MAXIMUM_BEAM_NODE_COUNT);
    insert_beam_node(static_cast<std::int32_t>(count), std::make_unique<SupportBeamNode>(relative_position, node_type));
    return static_cast<std::int32_t>(count);
}

void SupportBeam::insert_new_beam_node(std::int32_t index, float relative_position, BeamNodeType node_type) {
    insert_beam_node(index, std::make_unique<SupportBeamNode>(relative_position, node_type));
}

bool Supports::insert_beam(bool allow_parallel_beam, std::int32_t index, SupportHandle const* start, SupportHandle const* end, bool clamp_rail_index,
                             BeamType type, SupportFlag const* flags, float first_size, float second_size, float roll, std::uint32_t color,
                             std::string* error) {
    SupportNode* start_node;
    SupportNode* end_node;
    auto const valid = validate_beam_nodes(allow_parallel_beam, *start, *end, clamp_rail_index, error, &start_node, &end_node);
    if (!valid) {
        return valid;
    }
    engine::Vector2<float> const size = {.x = first_size, .y = second_size};
    SupportFlag beam_flags = *flags;
    auto created = std::make_unique<SupportBeam>(this, start_node, end_node, type, &size, &beam_flags, color, roll);
    if (has_flag(created->flags, cache_index_flag)) {
        created->cache_index = current_cache_index;
    }
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT(position <= beams.size());
    auto* const beam = beams.insert(beams.begin() + position, std::move(created))->get();
    beam->set_owner_supports(this);
    beam->clear_prefab_index();
    if (coaster != nullptr) {
        std::uint32_t const changes = NODES_CHANGED_CHANGES;
        coaster->add_changes(changes);
    }
    return valid;
}

SupportBeam const* SupportBeam::query_as_beam() const {
    return this;
}

SelectableSupportComponent const* SupportBeam::query_selectable_component() const {
    return this;
}

ColorableSupportComponent const* SupportBeam::query_colorable_component() const {
    return this;
}

Support const* SupportBeam::as_support() const {
    return this;
}

void SupportBeam::set_offsets(float offset_x, float offset_y, float start_height, float end_height) {
    offset = {.x = offset_x, .y = offset_y};
    start_height_offset = start_height;
    end_height_offset = end_height;
}

void SupportBeam::set_roll(float angle) {
    roll = angle;
}

void SupportBeam::deselect_beam_nodes() {
    for (auto const& beam_node : beam_nodes) {
        if (beam_node->selected) {
            beam_node->selected = false;
        }
    }
}

BeamEndPositions SupportBeam::end_positions(engine::Vector3<float>& start, engine::Vector3<float>& end, SupportBeamFrames* frames,
                                              engine::Vector3<float>* raw_start, engine::Vector3<float>* raw_end) const {
    start = start_node->position(frames);
    if (raw_start != nullptr) {
        *raw_start = start;
    }
    end = end_node->position(frames);
    if (raw_end != nullptr) {
        *raw_end = end;
    }
    auto modified = BeamEndPositions::none;
    if (offset.x != 0 || offset.y != 0) {
        auto const absolute = (flags & SupportFlag::roll_mode) == SupportFlag::absolute_roll;
        engine::Vector3<float> local_end;
        beam_frame(start, end, absolute, frames->start_frame, local_end, roll);
        frames->end_frame = frames->start_frame;
        frames->end_frame = frames->end_frame.with_translation(local_end);
        engine::Vector3<float> const local_offset = {.x = offset.x, .y = offset.y, .z = 0};
        engine::Vector3<float> moved;
        engine::transform_point_matrix4x3rm_dispatched(frames->start_frame, local_offset, moved);
        start = moved;
        engine::transform_point_matrix4x3rm_dispatched(frames->end_frame, local_offset, moved);
        end = moved;
        modified = BeamEndPositions::leading_point | BeamEndPositions::trailing_point;
    }
    if (start_height_offset != 0) {
        start.y = start_height_offset + start.y;
        modified |= BeamEndPositions::leading_point;
    }
    if (end_height_offset != 0) {
        end.y = end_height_offset + end.y;
        modified |= BeamEndPositions::trailing_point;
    }
    if (start_extension == 0 && end_extension == 0) {
        return modified;
    }
    auto const difference = end - start;
    frames->direction = engine::normalized(difference);
    if (start_extension != 0) {
        auto const shift = frames->direction * start_extension;
        start = start - shift;
        modified |= BeamEndPositions::leading_point;
    }
    if (end_extension != 0) {
        auto const shift = frames->direction * end_extension;
        end = shift + end;
        modified |= BeamEndPositions::trailing_point;
    }
    return modified;
}

float SupportBeam::diameter() const {
    if (type != BeamType::pipe && type != BeamType::steel_cable) {
        return 0;
    }
    return size.x;
}

engine::Vector2<float> SupportBeam::dimensions() const {
    switch (type) {
    case BeamType::l_beam:
    case BeamType::i_beam:
    case BeamType::box_beam:
    case BeamType::wooden_beam:
    case BeamType::c_beam:
    case BeamType::rounded_hollow_beam:
    case BeamType::hollow_beam:
        return size;
    case BeamType::looping_box_beam: {
        constexpr auto FIXED_SIZE = 0.646f;
        return {.x = FIXED_SIZE, .y = FIXED_SIZE};
    }
    default:
        return {};
    }
}

float SupportBeam::length() const {
    engine::Vector3<float> start;
    engine::Vector3<float> end;
    SupportBeamFrames frames;
    end_positions(start, end, &frames, nullptr, nullptr);
    return engine::length(end - start);
}

float SupportBeam::closest_relative_position(engine::Vector3<float> const& point) const {
    engine::Vector3<float> start;
    engine::Vector3<float> end;
    SupportBeamFrames frames;
    end_positions(start, end, &frames, nullptr, nullptr);
    auto const direction = end - start;
    auto parameter = 0.0f;
    engine::squared_distance_to_segment(point, start, direction, parameter);
    auto const clamped = std::fmin(parameter, 1.0f);
    return parameter > 0 ? clamped : 0.0f;
}

void SupportBeam::frame_at(float relative_position, engine::Matrix4x3rm<float>& frame, SupportBeamFrames* frames) const {
    engine::Vector3<float> start;
    engine::Vector3<float> end;
    end_positions(start, end, frames, nullptr, nullptr);
    auto const absolute = (flags & SupportFlag::roll_mode) == SupportFlag::absolute_roll;
    engine::Vector3<float> local_end;
    beam_frame(start, end, absolute, frame, local_end, roll);
    if (relative_position == 0) {
        return;
    }
    if (relative_position == 1.0f) {
        frame = frame.with_translation(local_end);
        return;
    }
    auto const remaining = 1.0f - relative_position;
    auto const kept_x = remaining * frame.rows[0][3];
    auto const kept_y = remaining * frame.rows[1][3];
    auto const kept_z = remaining * frame.rows[2][3];
    auto const moved_x = local_end.x * relative_position;
    auto const moved_y = local_end.y * relative_position;
    auto const moved_z = local_end.z * relative_position;
    frame.rows[0][3] = kept_x + moved_x;
    frame.rows[1][3] = kept_y + moved_y;
    frame.rows[2][3] = kept_z + moved_z;
}
}
