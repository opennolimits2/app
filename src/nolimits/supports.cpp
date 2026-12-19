#include "nolimits/supports.hpp"

#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/intersection.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/string_tools.hpp"
#include "engine/vector.hpp"
#include "engine/xml.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/beam_node.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/colorable_support_component.hpp"
#include "nolimits/commands/add_beam_node_command.hpp"
#include "nolimits/commands/add_footer_node_command.hpp"
#include "nolimits/commands/add_free_node_command.hpp"
#include "nolimits/commands/change_beam_start_or_end_node_command.hpp"
#include "nolimits/commands/modify_beam_node_rel_pos_command.hpp"
#include "nolimits/commands/move_support_beam_node_between_beams_command.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/editor_import_export_commands.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_module.hpp"
#include "nolimits/final_render_station.hpp"
#include "nolimits/final_render_station_building.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/path_geometry.hpp"
#include "nolimits/prefab_support_component.hpp"
#include "nolimits/section.hpp"
#include "nolimits/segment_mesh.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/station_layout.hpp"
#include "nolimits/station_wall_graph.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_beam_nodes_pick_object.hpp"
#include "nolimits/support_beams_build.hpp"
#include "nolimits/support_beams_pick_object.hpp"
#include "nolimits/support_clear_attached_beams_cache_node_iterator.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/support_footer.hpp"
#include "nolimits/support_footer_nodes_pick_object.hpp"
#include "nolimits/support_free_nodes.hpp"
#include "nolimits/support_free_nodes_pick_object.hpp"
#include "nolimits/support_handle.hpp"
#include "nolimits/support_prefab.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_template.hpp"
#include "nolimits/support_template_or_prefab.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/supports_beam_merge.hpp"
#include "nolimits/supports_buffer.hpp"
#include "nolimits/supports_owning_multi_object_pick_object.hpp"
#include "nolimits/supports_xml.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/unit_system.hpp"
#include "nolimits/wood_magic_implementation.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

namespace {
constexpr std::uint32_t NODES_CHANGED_CHANGES = 0x4000;
constexpr std::uint32_t prefab_properties_mask = 0xff;
constexpr std::uint32_t PREFAB_PROPERTIES_COUNT = 6;

constexpr double DEFAULT_JOINT_ANGLE_LIMIT = engine::radians(100.0);

}

void Supports::attach_owned_object(engine::IntrusivePointer<SupportsOwningMultiObjectPickObject> Supports::*member, SupportsOwningMultiObjectPickObject* object) {
    (this->*member).reset(object);
    (this->*member)->owner_supports = this;
}

Supports::Supports() : joint_angle_limit(DEFAULT_JOINT_ANGLE_LIMIT) {
    attach_owned_object(&Supports::free_nodes_pick_object, new SupportFreeNodesPickObject);
    attach_owned_object(&Supports::beams_pick_object, new SupportBeamsPickObject);
    attach_owned_object(&Supports::footer_nodes_pick_object, new SupportFooterNodesPickObject);
}

void SupportBeamNode::set_node_type(BeamNodeType type) {
    node_type = type;
    if (owner_beam == nullptr) {
        return;
    }
    auto* const supports = owner_beam->owner_supports;
    if (supports == nullptr) {
        return;
    }
    auto* const owner_coaster = supports->coaster;
    if (owner_coaster == nullptr) {
        return;
    }
    std::uint32_t const changes = NODES_CHANGED_CHANGES;
    owner_coaster->add_changes(changes);
}

void SupportBeamNode::set_relative_position(float new_relative_position) {
    relative_position = new_relative_position > 0.0f ? (new_relative_position < 1.0f ? new_relative_position : 1.0f) : 0.0f;
    if (owner_beam == nullptr || owner_beam->owner_supports == nullptr || owner_beam->owner_supports->coaster == nullptr) {
        return;
    }
    std::uint32_t const changes = NODES_CHANGED_CHANGES;
    owner_beam->owner_supports->coaster->add_changes(changes);
}

namespace {
bool is_visited(SupportBeam const* beam) {
    return has_flag(beam->flags, SupportFlag::visited);
}

float span_length(SupportBeam const* beam) {
    engine::Vector3<float> start;
    engine::Vector3<float> end;
    SupportBeamFrames frames;
    beam->end_positions(start, end, &frames, nullptr, nullptr);
    return engine::length(end - start);
}

SupportBeam* unvisited_chained_beam(SupportNode const* node, SupportBeam const* beam, bool starting_at_node) {
    auto const count = node->attached_beam_count();
    for (auto index = 0; index < count; ++index) {
        auto* const candidate = node->attached_beam(index);
        if (candidate == beam || candidate->type != BeamType::wooden_catwalk || is_visited(candidate)) {
            continue;
        }
        auto const* const joined_node = starting_at_node ? candidate->start_node : candidate->end_node;
        if (joined_node == node) {
            return candidate;
        }
    }
    return nullptr;
}
}

void SupportBeam::update_chain_length() {
    auto* beam = this;
    auto accumulated = 0.0f;
    for (;;) {
        beam->flags |= SupportFlag::visited;
        beam->accumulated_length = accumulated;
        auto const beam_length = span_length(beam);
        auto const* const node = beam->end_node;
        if (node->cache_first_attached_beam == nullptr) {
            break;
        }
        accumulated = accumulated + beam_length;
        auto* const next = unvisited_chained_beam(node, beam, true);
        if (next == nullptr) {
            break;
        }
        beam = next;
    }
    auto* current = this;
    for (auto const* node = current->start_node; node->cache_first_attached_beam != nullptr; node = current->start_node) {
        auto const current_accumulated = current->accumulated_length;
        auto* const previous = unvisited_chained_beam(node, current, false);
        if (previous == nullptr) {
            return;
        }
        previous->flags |= SupportFlag::visited;
        previous->accumulated_length = current_accumulated - span_length(previous);
        current = previous;
    }
}

void Supports::update_beam_chains() {
    for (auto const& beam : beams) {
        beam->flags &= ~SupportFlag::visited;
    }
    for (auto const& beam : generated_beams) {
        beam->flags &= ~SupportFlag::visited;
    }
    if (!beams.empty()) {
        for (auto changed = true; changed;) {
            changed = false;
            for (auto const& beam : beams) {
                if ((beam->type == BeamType::steel_spine || beam->type == BeamType::wooden_catwalk) && !is_visited(beam.get())) {
                    beam->update_chain_length();
                    changed = true;
                }
            }
        }
    }
    if (!generated_beams.empty()) {
        for (auto changed = true; changed;) {
            changed = false;
            for (auto const& beam : generated_beams) {
                if (beam->type == BeamType::wooden_catwalk && !is_visited(beam.get())) {
                    beam->update_chain_length();
                    changed = true;
                }
            }
        }
    }
    for (auto const& beam : beams) {
        beam->flags &= ~SupportFlag::visited;
    }
    for (auto const& beam : generated_beams) {
        beam->flags &= ~SupportFlag::visited;
    }
}

namespace {
struct CacheAssertLines {
    std::int32_t start;
    std::int32_t end;
    std::int32_t distinct;
};

}

void Supports::attach_beams_to_cache(std::vector<std::unique_ptr<SupportBeam>> const& attached_beams) {
    for (auto const& beam : attached_beams) {
        auto* const start = beam->start_node;
        auto* const end = beam->end_node;
        ASSERT(start->is_known_node());
        ASSERT(end->is_known_node());
        ASSERT(start != end);
        beam->cache_next_attached_beam_at_start_node = nullptr;
        beam->cache_next_attached_beam_at_end_node = nullptr;
        start->attach_beam_to_cache(beam.get());
        end->attach_beam_to_cache(beam.get());
    }
}

void Supports::clear_node_caches() {
    SupportClearAttachedBeamsCacheNodeIterator clearing;
    iterate_nodes(clearing, true, true);
}

void Supports::update_attached_beams_cache() {
    clear_node_caches();
    attach_beams_to_cache(beams);
    attach_beams_to_cache(generated_beams);
    attached_beams_cache_valid = true;
}

void Supports::clear_attached_beams_cache() {
    clear_node_caches();
    for (auto const& beam : beams) {
        beam->cache_next_attached_beam_at_start_node = nullptr;
        beam->cache_next_attached_beam_at_end_node = nullptr;
    }
    for (auto const& beam : generated_beams) {
        beam->cache_next_attached_beam_at_start_node = nullptr;
        beam->cache_next_attached_beam_at_end_node = nullptr;
    }
    attached_beams_cache_valid = false;
}

namespace {
constexpr std::int32_t MAXIMUM_RAIL_CONNECTOR_NODE = 5;
}

template <typename Element>
Element* Supports::element_at(std::vector<std::unique_ptr<Element>> const& elements, std::int32_t index) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    if (position >= elements.size()) {
        return nullptr;
    }
    return elements[position].get();
}

SupportTrackPoint* Supports::resolve_track_point(SupportHandle const& handle) const {
    auto const* const coaster = this->coaster;
    if (coaster == nullptr || handle.index < 0) {
        return nullptr;
    }
    auto const& tracks = coaster->custom_tracks;
    if (handle.index >= static_cast<std::int32_t>(tracks.size())) {
        return nullptr;
    }
    auto const track_index = static_cast<std::size_t>(static_cast<std::uint32_t>(handle.index));
    ASSERT_VECTOR_INDEX(track_index, tracks.size());
    auto const point_index = handle.sub_index;
    if (point_index < 0) {
        return nullptr;
    }
    auto const* const track = tracks[track_index].get();
    if (point_index >= track->support_track_point_count()) {
        return nullptr;
    }
    return track->support_track_point(point_index);
}

SupportBeam* Supports::resolve_beam(SupportHandle const& handle) const {
    if (handle.type != SupportHandleType::beam) {
        return nullptr;
    }
    return element_at(beams, handle.index);
}

std::int32_t Supports::beam_index(SupportBeam const* beam) const {
    if (static_cast<std::int32_t>(beams.size()) < 1) {
        return -1;
    }
    auto const count = static_cast<std::uint64_t>(static_cast<std::uint32_t>(beams.size()));
    for (std::uint64_t index = 0; index != count; ++index) {
        if (beams[index].get() == beam) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

SupportBeamNode* Supports::resolve_beam_node(SupportHandle const& handle) const {
    if (handle.type != SupportHandleType::beam_node) {
        return nullptr;
    }
    auto const* const beam = element_at(beams, handle.index);
    if (beam == nullptr) {
        return nullptr;
    }
    auto const node_index = static_cast<std::int64_t>(handle.sub_index);
    auto const count = beam->beam_nodes.size();
    if (static_cast<std::uint32_t>(node_index) >= static_cast<std::uint32_t>(count)) {
        return nullptr;
    }
    ASSERT_VECTOR_INDEX(static_cast<std::size_t>(node_index), count);
    return beam->beam_nodes[node_index].get();
}

SupportFreeNode* Supports::resolve_free_node(SupportHandle const& handle) const {
    if (handle.type != SupportHandleType::free_node) {
        return nullptr;
    }
    return element_at(free_nodes, handle.index);
}

SupportRailNode* Supports::resolve_rail_node(SupportHandle const& handle) const {
    if (handle.type != SupportHandleType::rail_node) {
        return nullptr;
    }
    auto const* const point = resolve_track_point(handle);
    if (point == nullptr) {
        return nullptr;
    }
    ASSERT(handle.type == SupportHandleType::rail_node);
    if (static_cast<std::uint32_t>(handle.rail_index) > static_cast<std::uint32_t>(MAXIMUM_RAIL_CONNECTOR_NODE)) {
        return nullptr;
    }
    return point->rail_connector.get()->support_node(handle.rail_index, false);
}

SupportRailConnector* Supports::resolve_rail_connector(SupportHandle const& handle) const {
    if (handle.type != SupportHandleType::rail_connector) {
        return nullptr;
    }
    auto const* const point = resolve_track_point(handle);
    if (point == nullptr) {
        return nullptr;
    }
    return point->rail_connector.get();
}

Support* Supports::resolve_support(SupportHandle const& handle) const {
    switch (handle.type) {
    case SupportHandleType::free_node:
        return element_at(free_nodes, handle.index);
    case SupportHandleType::footer_node:
        return element_at(footer_nodes, handle.index);
    case SupportHandleType::rail_node:
        return resolve_rail_node(handle);
    case SupportHandleType::beam_node:
        return resolve_beam_node(handle);
    case SupportHandleType::beam:
        return element_at(beams, handle.index);
    case SupportHandleType::rail_connector:
        return resolve_rail_connector(handle);
    default:
        return nullptr;
    }
}

template <typename Element>
std::int64_t Supports::element_index(std::vector<std::unique_ptr<Element>> const& elements, void const* wanted) {
    for (std::size_t index = 0; index < elements.size(); ++index) {
        if (elements[index].get() == wanted) {
            return static_cast<std::int64_t>(index);
        }
    }
    return -1;
}

SupportHandle Supports::indexed_handle(SupportHandleType type, std::int64_t index) {
    if (index < 0) {
        return {};
    }
    ASSERT(static_cast<std::uint64_t>(index) < std::uint64_t(INT32_MAX));
    return {.type = type, .index = static_cast<std::int32_t>(index), .sub_index = 0, .rail_index = 0};
}

template <typename Visit>
bool Supports::for_each_support_track_point(Visit const& visit) const {
    if (coaster == nullptr) {
        return false;
    }
    auto const track_count = coaster->custom_tracks.size();
    if (static_cast<std::int32_t>(track_count) < 1) {
        return false;
    }
    auto const tracks_to_visit = static_cast<std::uint64_t>(static_cast<std::uint32_t>(track_count));
    for (std::uint64_t track_index = 0; track_index < tracks_to_visit; ++track_index) {
        auto const& tracks = coaster->custom_tracks;
        ASSERT_VECTOR_INDEX(track_index, tracks.size());
        auto const* const track = tracks[track_index].get();
        auto const point_count = track->support_track_point_count();
        for (auto point_index = 0; point_index < point_count; ++point_index) {
            if (visit(static_cast<std::int32_t>(track_index), point_index, track->support_track_point(point_index))) {
                return true;
            }
        }
    }
    return false;
}

SupportHandle Supports::to_handle(Support const* support) const {
    if (support == nullptr) {
        return {};
    }
    auto const* const node = support->query_as_node();
    if (node == nullptr) {
        auto const* const beam = support->query_as_beam();
        if (beam != nullptr) {
            return indexed_handle(SupportHandleType::beam, element_index(beams, beam));
        }
        auto const* const connector = support->query_as_rail_connector();
        if (connector == nullptr) {
            return {};
        }
        SupportHandle found;
        for_each_support_track_point([&](std::int32_t track_index, std::int32_t point_index, SupportTrackPoint* point) {
            if (point->rail_connector.get() != connector) {
                return false;
            }
            found = {.type = SupportHandleType::rail_connector, .index = track_index, .sub_index = point_index, .rail_index = 0};
            return true;
        });
        return found;
    }
    auto const* const footer = node->query_as_footer_node();
    if (footer != nullptr) {
        return indexed_handle(SupportHandleType::footer_node, element_index(footer_nodes, footer));
    }
    auto const* const free_node = node->query_as_free_node();
    if (free_node != nullptr) {
        return indexed_handle(SupportHandleType::free_node, element_index(free_nodes, free_node));
    }
    auto const* const rail_node = node->query_as_rail_node();
    if (rail_node != nullptr) {
        SupportHandle found;
        for_each_support_track_point([&](std::int32_t track_index, std::int32_t point_index, SupportTrackPoint* point) {
            auto* const connector = point->rail_connector.get();
            for (auto rail_index = 0; rail_index <= MAXIMUM_RAIL_CONNECTOR_NODE; ++rail_index) {
                if (connector->support_node(rail_index, false) == rail_node) {
                    found = {.type = SupportHandleType::rail_node, .index = track_index, .sub_index = point_index, .rail_index = rail_index};
                    return true;
                }
            }
            return false;
        });
        return found;
    }
    auto const* const beam_node = node->query_as_beam_node();
    if (beam_node == nullptr) {
        return {};
    }
    auto const* const owner = beam_node->owner_beam;
    for (std::size_t beam_index = 0; beam_index < beams.size(); ++beam_index) {
        if (beams[beam_index].get() != owner) {
            continue;
        }
        auto const node_count = owner->beam_nodes.size();
        if (static_cast<std::int32_t>(node_count) < 1) {
            continue;
        }
        auto const nodes_to_visit = static_cast<std::uint64_t>(static_cast<std::uint32_t>(node_count));
        for (std::uint64_t node_index = 0; node_index != nodes_to_visit; ++node_index) {
            ASSERT(node_index != node_count);
            if (owner->beam_nodes[node_index].get() != beam_node) {
                continue;
            }
            ASSERT(beam_index < std::uint64_t(INT32_MAX));
            return {.type = SupportHandleType::beam_node,
                    .index = static_cast<std::int32_t>(beam_index),
                    .sub_index = static_cast<std::int32_t>(node_index),
                    .rail_index = 0};
        }
    }
    return {};
}

template <typename Element>
SupportNode* Supports::node_at(std::vector<std::unique_ptr<Element>> const& elements, std::int32_t index) {
    if (index < 0) {
        return nullptr;
    }
    auto const position = static_cast<std::size_t>(static_cast<std::uint32_t>(index));
    if (position >= elements.size()) {
        return nullptr;
    }
    return elements[position].get();
}

namespace {
bool beam_has_end(SupportBeam const* beam, void const* node) {
    return beam->start_node == node || beam->end_node == node;
}
}

SupportNode* Supports::resolve_node(SupportHandle const& handle, bool clamp_rail_index) const {
    switch (handle.type) {
    case SupportHandleType::free_node:
        return node_at(free_nodes, handle.index);
    case SupportHandleType::footer_node:
        return node_at(footer_nodes, handle.index);
    case SupportHandleType::rail_node: {
        auto const* const point = resolve_track_point(handle);
        if (point == nullptr) {
            return nullptr;
        }
        ASSERT(handle.type == SupportHandleType::rail_node);
        auto const rail_index = handle.rail_index;
        if (rail_index < 0) {
            return nullptr;
        }
        auto const within_connector = rail_index <= MAXIMUM_RAIL_CONNECTOR_NODE;
        if (!within_connector && !clamp_rail_index) {
            return nullptr;
        }
        return point->rail_connector.get()->support_node(within_connector ? rail_index : 0, false);
    }
    case SupportHandleType::beam_node: {
        if (handle.index < 0) {
            return nullptr;
        }
        auto const beam_position = static_cast<std::size_t>(static_cast<std::uint32_t>(handle.index));
        if (beam_position >= beams.size()) {
            return nullptr;
        }
        auto const node_index = handle.sub_index;
        if (node_index < 0) {
            return nullptr;
        }
        auto const* const beam = beams[beam_position].get();
        auto const count = beam->beam_nodes.size();
        if (node_index >= static_cast<std::int32_t>(count)) {
            return nullptr;
        }
        auto const node_position = static_cast<std::size_t>(static_cast<std::uint32_t>(node_index));
        ASSERT_VECTOR_INDEX(node_position, count);
        return beam->beam_nodes[node_position].get();
    }
    default:
        return nullptr;
    }
}

bool Supports::validate_beam_nodes(bool allow_parallel_beam, SupportHandle const& start, SupportHandle const& end, bool clamp_rail_index,
                                     std::string* error, SupportNode** start_node, SupportNode** end_node) const {
    if (start.type == SupportHandleType::none) {
        return engine::fail_with(error, "Start node is empty");
    }
    if (end.type == SupportHandleType::none) {
        return engine::fail_with(error, "End node is empty");
    }
    auto* const start_found = resolve_node(start, clamp_rail_index);
    if (start_found == nullptr) {
        return engine::fail_with(error, "Invalid start node");
    }
    auto* const end_found = resolve_node(end, clamp_rail_index);
    if (end_found == nullptr) {
        return engine::fail_with(error, "Invalid end node");
    }
    if (start_found == end_found) {
        return engine::fail_with(error, "Start node and end node are identical");
    }
    auto const start_type = start.type;
    auto const end_type = end.type;
    if (start_type == SupportHandleType::footer_node && end_type == SupportHandleType::footer_node) {
        return engine::fail_with(error, "Start node and end node are both footers");
    }
    if (!allow_parallel_beam) {
        for (auto const& beam : beams) {
            if (beam_has_end(beam.get(), start_found) && beam_has_end(beam.get(), end_found)) {
                return engine::fail_with(error, "There already is a beam between start node and end node");
            }
        }
    }
    auto same_beam = false;
    if (start_type == SupportHandleType::free_node && end_type == SupportHandleType::beam_node) {
        auto const* const free_node = element_at(free_nodes, start.index);
        same_beam = beam_has_end(resolve_beam_node(end)->owner_beam, free_node);
    } else if (start_type == SupportHandleType::beam_node && end_type == SupportHandleType::free_node) {
        auto const* const beam_node = resolve_beam_node(start);
        auto const* const free_node = end.type == SupportHandleType::free_node ? element_at(free_nodes, end.index) : nullptr;
        same_beam = beam_has_end(beam_node->owner_beam, free_node);
    } else if (start_type == SupportHandleType::beam_node && end_type == SupportHandleType::beam_node) {
        same_beam = start.index == end.index;
    }
    if (same_beam) {
        return engine::fail_with(error, "Start node and end node are on the same beam");
    }
    if (start_node != nullptr) {
        *start_node = start_found;
    }
    if (end_node != nullptr) {
        *end_node = end_found;
    }
    return true;
}

void Supports::insert_free_node(std::int32_t index, engine::Vector3<float> const& position, SupportFlag const& flags) {
    auto created = std::make_unique<SupportFreeNode>(this, position);
    created->flags = flags;
    auto const position_index = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT(position_index <= free_nodes.size());
    auto* const node = free_nodes.insert(free_nodes.begin() + position_index, std::move(created))->get();
    node->owner_supports = this;
    node->clear_prefab_index();
    if (coaster != nullptr) {
        std::uint32_t const changes = NODES_CHANGED_CHANGES;
        coaster->add_changes(changes);
    }
}

void Supports::insert_footer_node(std::int32_t index, engine::Vector3<float> const& position, FooterType type, FooterConnectionStyle style, std::uint32_t color,
                                    SupportFlag const& flags, float rotation, float height_offset) {
    auto created = std::make_unique<SupportFooterNode>(this, position, type, style, color, flags, rotation, height_offset);
    auto const position_index = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT(position_index <= footer_nodes.size());
    ASSERT(footer_nodes.size() < std::size_t(INT32_MAX - 1));
    auto* const node = footer_nodes.insert(footer_nodes.begin() + position_index, std::move(created))->get();
    node->owner_supports = this;
    node->clear_prefab_index();
    if (coaster != nullptr) {
        std::uint32_t const changes = NODES_CHANGED_CHANGES;
        coaster->add_changes(changes);
    }
}

SupportFreeNode* Supports::add_free_support_node(engine::Vector3<float> const& position, SupportFlag const* flags) {
    auto const count = free_nodes.size();
    ASSERT(count < std::size_t(INT32_MAX - 1));
    SupportFlag const node_flags = *flags;
    insert_free_node(static_cast<std::int32_t>(count), position, node_flags);
    return free_nodes[count].get();
}

SupportFooterNode* Supports::add_footer_support_node(engine::Vector3<float> const* position, FooterType type, FooterConnectionStyle style, float first,
                                                         float second, std::uint32_t color, SupportFlag const* flags) {
    auto const count = footer_nodes.size();
    ASSERT(count < std::size_t(INT32_MAX - 1));
    SupportFlag const node_flags = *flags;
    insert_footer_node(static_cast<std::int32_t>(count), *position, type, style, color, node_flags, first, second);
    auto const size = footer_nodes.size();
    ASSERT_VECTOR_INDEX(count, size);
    return footer_nodes[count].get();
}

std::uint32_t support_prefab_properties(SupportFlag const* index) {
    auto const properties = (static_cast<std::uint32_t>(*index) >> 4) & prefab_properties_mask;
    return properties < PREFAB_PROPERTIES_COUNT ? properties : 1;
}

namespace {
constexpr std::int32_t REJECTED_PREFAB_INDEX = -2;
constexpr float MINIMUM_BEAM_LENGTH = FLT_EPSILON;
constexpr float MINIMUM_NODE_SPACING = 0.1f;
constexpr float MAXIMUM_CROSS_BRACE_ROLL = 0.9f;
constexpr double SPACING_WINDOW = 1.5;

SupportBeamNode* added_beam_node(SupportBeam& beam, std::int32_t index) {
    auto const position = static_cast<std::uint32_t>(index);
    ASSERT_VECTOR_INDEX(position, beam.beam_nodes.size());
    return beam.beam_nodes[position].get();
}
}

bool Supports::prefab_index_rejected(std::int32_t prefab_index) {
    return prefab_index < 0 && prefab_index != REJECTED_PREFAB_INDEX;
}

SupportFreeNode* Supports::add_generated_free_node(std::int32_t prefab_index, engine::Vector3<float> const* position) {
    if (prefab_index_rejected(prefab_index)) {
        return nullptr;
    }
    auto node = std::make_unique<SupportFreeNode>(this, *position);
    node->prefab_index = prefab_index;
    return generated_free_nodes.emplace_back(std::move(node)).get();
}

SupportFooterNode* Supports::add_generated_footer_node(std::int32_t prefab_index, engine::Vector3<float> const* position, FooterType type,
                                                           FooterConnectionStyle style, std::uint32_t color, SupportFlag const* flags, float rotation,
                                                           float height_offset) {
    if (prefab_index_rejected(prefab_index)) {
        return nullptr;
    }
    auto node = std::make_unique<SupportFooterNode>(this, *position, type, style, color, *flags, rotation, height_offset);
    node->set_prefab_index(prefab_index);
    node->update_placement();
    return generated_footer_nodes.emplace_back(std::move(node)).get();
}

SupportBeam* Supports::add_generated_beam(std::int32_t prefab_index, SupportNode* start, SupportNode* end, BeamType type,
                                              SupportFlag const* flags, std::uint32_t color, float width, float height, float roll) {
    if (prefab_index_rejected(prefab_index)) {
        return nullptr;
    }
    engine::Vector2<float> const size = {.x = width, .y = height};
    SupportFlag const beam_flags = *flags;
    auto beam = std::make_unique<SupportBeam>(this, start, end, type, &size, &beam_flags, color, roll);
    beam->set_prefab_index(prefab_index);
    return generated_beams.emplace_back(std::move(beam)).get();
}

SupportBeamNode* Supports::add_ungenerated_beam_node(std::int32_t prefab_index, SupportBeam* beam, float relative_position) {
    if (prefab_index_rejected(prefab_index)) {
        return nullptr;
    }
    return added_beam_node(*beam, beam->add_beam_node(relative_position, BeamNodeType::standard_node));
}

SupportBeamNode* Supports::add_generated_beam_node(std::int32_t prefab_index, SupportBeam* beam, float relative_position) {
    if (prefab_index_rejected(prefab_index)) {
        return nullptr;
    }
    return added_beam_node(*beam, beam->add_beam_node(relative_position, BeamNodeType::flange));
}

void Supports::add_generated_beam_nodes(std::int32_t prefab_index, SupportBeam* beam, bool at_start, bool at_end,
                                          float start_distance, float end_distance, float minimum_spacing) {
    if (prefab_index_rejected(prefab_index)) {
        return;
    }
    engine::Vector3<float> start;
    engine::Vector3<float> end;
    SupportBeamFrames frames;
    beam->end_positions(start, end, &frames, nullptr, nullptr);
    auto const length = engine::length(end - start);
    auto const start_margin = std::fmax(start_distance, 0.0f);
    auto const end_margin = std::fmax(end_distance, 0.0f);
    auto const remaining = length - start_margin - end_margin;
    if (!(length >= MINIMUM_BEAM_LENGTH && remaining >= MINIMUM_BEAM_LENGTH)) {
        return;
    }
    auto const spacing = std::fmax(minimum_spacing, MINIMUM_NODE_SPACING);
    auto const remaining_double = static_cast<double>(remaining);
    auto const spacing_double = static_cast<double>(spacing);
    if (!(spacing_double * SPACING_WINDOW <= remaining_double)) {
        if (!(remaining >= spacing * 0.5f)) {
            return;
        }
        if (at_start && at_end) {
            add_generated_beam_node(prefab_index, beam, start_margin / length);
            add_generated_beam_node(prefab_index, beam, (length - end_margin) / length);
            return;
        }
        if (at_start) {
            add_generated_beam_node(prefab_index, beam, start_margin / length);
            return;
        }
        if (at_end) {
            add_generated_beam_node(prefab_index, beam, (length - end_margin) / length);
            return;
        }
        add_generated_beam_node(prefab_index, beam, 0.5f);
        return;
    }
    auto const count = segment_count(SegmentRounding::nearest, remaining_double, spacing_double);
    if (count < 0) {
        return;
    }
    auto const following = static_cast<std::uint32_t>(count) + 1;
    std::uint32_t index = 0;
    do {
        auto const boundary = static_cast<float>(
            segment_boundary_position(static_cast<std::int32_t>(index), count, remaining_double, remaining_double, 0.0, remaining_double));
        added_beam_node(*beam, beam->add_beam_node((start_margin + boundary) / length, BeamNodeType::flange));
        ++index;
    } while (following != index);
}

void Supports::add_generated_beam_end_and_interior_nodes(std::int32_t prefab_index, SupportBeam* beam, bool at_start, bool at_end,
                                                           float start_distance, float end_distance, float minimum_spacing) {
    if (prefab_index_rejected(prefab_index)) {
        return;
    }
    engine::Vector3<float> start;
    engine::Vector3<float> end;
    SupportBeamFrames frames;
    beam->end_positions(start, end, &frames, nullptr, nullptr);
    auto const length = engine::length(end - start);
    auto const start_margin = std::fmax(start_distance, 0.0f);
    auto const end_margin = std::fmax(end_distance, 0.0f);
    auto const remaining = length - start_margin - end_margin;
    if (!(length >= MINIMUM_BEAM_LENGTH && remaining >= MINIMUM_BEAM_LENGTH)) {
        return;
    }
    if (at_start) {
        added_beam_node(*beam, beam->add_beam_node(start_margin / length, BeamNodeType::flange));
    }
    if (at_end) {
        added_beam_node(*beam, beam->add_beam_node((length - end_margin) / length, BeamNodeType::flange));
    }
    auto const spacing = std::fmax(minimum_spacing, MINIMUM_NODE_SPACING);
    auto const remaining_double = static_cast<double>(remaining);
    auto const spacing_double = static_cast<double>(spacing);
    if (!(spacing_double * SPACING_WINDOW <= remaining_double)) {
        return;
    }
    auto const count = segment_count(SegmentRounding::nearest, remaining_double, spacing_double);
    if (count < 2) {
        return;
    }
    std::int32_t index = 1;
    do {
        auto const boundary = static_cast<float>(segment_boundary_position(index, count, remaining_double, remaining_double, 0.0, remaining_double));
        added_beam_node(*beam, beam->add_beam_node((start_margin + boundary) / length, BeamNodeType::flange));
        ++index;
    } while (count != index);
}

void Supports::add_generated_cross_braces(std::int32_t prefab_index, SupportBeam* first, SupportBeam* second, std::uint8_t type,
                                            std::uint32_t color, bool dims_tunnel, float spacing, float size, float roll, float extension) {
    if (prefab_index_rejected(prefab_index)) {
        return;
    }
    auto const beam_flags = with_flag(support_flags_from_properties(type), SupportFlag::dims_tunnel, dims_tunnel);
    engine::Vector3<float> first_start;
    engine::Vector3<float> first_end;
    engine::Vector3<float> second_start;
    engine::Vector3<float> second_end;
    SupportBeamFrames frames;
    first->end_positions(first_start, first_end, &frames, nullptr, nullptr);
    second->end_positions(second_start, second_end, &frames, nullptr, nullptr);
    auto const maximum_size = first->size.x < second->size.x ? second->size.x : first->size.x;
    auto const first_end_before = first_end.y;
    auto const first_start_before = first_start.y;
    if (first_start.y > first_end.y) {
        std::swap(first_start, first_end);
    }
    auto const second_end_before = second_end.y;
    auto const second_start_before = second_start.y;
    if (second_start.y > second_end.y) {
        std::swap(second_start, second_end);
    }
    auto const limited_roll = roll > -MAXIMUM_CROSS_BRACE_ROLL ? std::fmin(roll, MAXIMUM_CROSS_BRACE_ROLL) : -MAXIMUM_CROSS_BRACE_ROLL;
    auto const first_height = first_end.y - first_start.y;
    auto const second_height = second_end.y - second_start.y;
    if (!(first_height >= MINIMUM_BEAM_LENGTH && second_height >= MINIMUM_BEAM_LENGTH)) {
        return;
    }
    auto const lower = first_start.y < second_start.y ? second_start.y : first_start.y;
    auto const upper = second_end.y < first_end.y ? second_end.y : first_end.y;
    auto const overlap = upper - lower;
    if (!(overlap >= MINIMUM_BEAM_LENGTH)) {
        return;
    }
    auto const overlap_double = static_cast<double>(overlap);
    auto const count = segment_count(SegmentRounding::nearest, overlap_double, static_cast<double>(spacing));
    if (count < 2) {
        return;
    }
    auto const upper_double = static_cast<double>(upper);
    auto const lower_double = static_cast<double>(lower);
    auto const step_height = overlap / static_cast<float>(count);
    auto const brace_size = maximum_size + extension;
    std::int32_t index = 1;
    do {
        auto const boundary = static_cast<float>(segment_boundary_position(index, count, overlap_double, overlap_double, lower_double, upper_double));
        auto const height = limited_roll * step_height + boundary;
        auto first_relative = (height - first_start.y) / first_height;
        if (first_start_before > first_end_before) {
            first_relative = 1.0f - first_relative;
        }
        auto* const first_node = added_beam_node(*first, first->add_beam_node(first_relative, BeamNodeType::standard_node));
        auto second_relative = (height - second_start.y) / second_height;
        if (second_start_before > second_end_before) {
            second_relative = 1.0f - second_relative;
        }
        auto* const second_node = added_beam_node(*second, second->add_beam_node(second_relative, BeamNodeType::standard_node));
        SupportFlag const flags = beam_flags;
        auto* const brace = add_generated_beam(prefab_index, first_node, second_node, BeamType::pipe, &flags, color, size, size, 0.0f);
        if (extension != 0.0f) {
            brace->start_extension = extension;
            brace->end_extension = extension;
        }
        add_generated_beam_nodes(prefab_index, brace, true, true, brace_size, brace_size, 10.0f);
        ++index;
    } while (count != index);
}

float height_above_terrain_blend(engine::Vector3<float> const& position, Terrain const* terrain, float slope, float scale) {
    auto height = position.y;
    if (terrain != nullptr) {
        engine::Vector3<float> ground = {.x = position.x, .y = 0, .z = position.z};
        engine::Vector3<float> normal;
        terrain->height_and_normal_at(ground, normal, false);
        height = height - ground.y;
    }
    if (!(height > 0.0f)) {
        return 0.0f;
    }
    auto const depth = -height;
    auto const decay = 1.0f - std::exp(std::tan(slope) * depth / scale);
    return 0.0f + scale * decay;
}

}

namespace nolimits {

void Supports::detach_and_clear(std::vector<std::unique_ptr<SupportBeam>>& detached_beams) {
    for (auto remaining = detached_beams.size(); remaining != 0;) {
        auto& beam = detached_beams[remaining - 1];
        auto* const owner = beam->owner_supports;
        if (owner != nullptr) {
            auto* const pick_object = beam->pick_object.get();
            if (pick_object != nullptr) {
                erase_pick_object(owner->pick_objects, pick_object);
            }
            beam->owner_supports = nullptr;
        }
        --remaining;
        beam->cache_next_attached_beam_at_start_node = nullptr;
        beam->cache_next_attached_beam_at_end_node = nullptr;
        beam.reset();
    }
    detached_beams.clear();
}

template <typename Node>
void Supports::detach_and_clear(std::vector<std::unique_ptr<Node>>& nodes) {
    for (auto& node : nodes) {
        node->owner_supports = nullptr;
        node.reset();
    }
    nodes.clear();
}

Supports::~Supports() {
    detach_and_clear(beams);
    beams_pick_object->owner_supports = nullptr;
    beams_pick_object.reset();
    detach_and_clear(free_nodes);
    free_nodes_pick_object->owner_supports = nullptr;
    free_nodes_pick_object.reset();
    detach_and_clear(footer_nodes);
    footer_nodes_pick_object->owner_supports = nullptr;
    footer_nodes_pick_object.reset();
    ASSERT(pick_objects.empty());
    detach_and_clear(generated_beams);
    detach_and_clear(generated_footer_nodes);
    for (auto& attachment : attachments) {
        attachment.reset();
    }
    attachments.clear();
    detach_and_clear(generated_free_nodes);
    generated_objects.clear();
}

}

namespace nolimits {

SupportFreeNode* Supports::add_free_node_at(engine::Vector3<float> const& position, SupportFlag flags) {
    return add_free_support_node(position, &flags);
}

void Supports::reset_shared() {
    wood_magic.reset();
}

namespace {
struct SupportsBufferScope {
    SupportsBuffer buffer;

    SupportsBufferScope() = default;
    SupportsBufferScope(SupportsBufferScope const&) = delete;
    SupportsBufferScope& operator=(SupportsBufferScope const&) = delete;
};
}

void Supports::build(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table,
                       CoasterStyleSettings* style_settings, NLCoaster* coaster) {
    SupportsBufferScope scope;
    auto step = job_state->begin_progress_step(10);
    step.set(1, nullptr);
    restore_original_beams(job_state, scope.buffer);
    update_attached_beams_cache();
    update_beam_chains();
    step.set(4, nullptr);
    build_beams(render_entities, job_state, table, style_settings, coaster);
    step.set(3, nullptr);
    build_footers(render_entities, job_state, table, style_settings);
    step.set(2, nullptr);
    if (coaster != nullptr) {
        build_rail_connectors(render_entities, job_state, table, coaster);
    }
    clear_attached_beams_cache();
    exchange_beams(scope.buffer.original_beams);
    remove_marked_supports();
}

void Supports::export_prefab(SupportXmlIdentifiers& identifiers, engine::XMLTagElement* supports_tag, SupportTrackPoint* point,
                               SupportRailConnector* connector, double center_rails_coord, std::int32_t custom_track_index) {
    auto* const prefab = supports_tag->add_tag_element("prefab");
    prefab->add_double_attribute("center_rails_coord", center_rails_coord);
    prefab->add_int32_attribute("custom_track_index", custom_track_index);
    prefab->add_attribute("path", connector->path().text);
    for (std::int32_t index = 0; index != 3; ++index) {
        auto const value = connector->parameters[static_cast<std::size_t>(index)];
        if (value == 0.0) {
            continue;
        }
        auto* const parameter = prefab->add_tag_element("param");
        parameter->add_int32_attribute("index", index);
        parameter->add_double_attribute("value", value);
    }
    auto const flags = connector->flags;
    write_support_flags(prefab, &flags, static_cast<std::uint32_t>(connector->color_index));
    auto* const atomization = prefab->add_tag_element("atomization");
    auto* const atomized_supports = atomization->add_tag_element("supports");
    auto const generated = generated_object_index(point);
    if (generated == -1) {
        return;
    }
    auto const free_node_count = generated_free_nodes.size();
    for (std::size_t index = 0; index != free_node_count; ++index) {
        auto* const node = checked_support_element(generated_free_nodes, index);
        if (node->prefab_index != generated) {
            continue;
        }
        node->export_xml(identifiers, atomized_supports);
    }
    auto const footer_node_count = generated_footer_nodes.size();
    for (std::size_t index = 0; index != footer_node_count; ++index) {
        auto* const node = checked_support_element(generated_footer_nodes, index);
        if (node->prefab_index == generated) {
            node->export_xml(identifiers, atomized_supports);
        }
    }
    auto const attachment_count = attachments.size();
    for (std::size_t index = 0; index != attachment_count; ++index) {
        auto* const attachment = checked_support_element(attachments, index);
        if (attachment->prefab_index == generated) {
            export_support_rail_connector(identifiers, atomized_supports, attachment, center_rails_coord, custom_track_index);
        }
    }
    for (auto const& beam : generated_beams) {
        if (beam->prefab_index == generated) {
            export_support_beam(identifiers, atomized_supports, beam.get());
        }
    }
}

namespace {
constexpr auto LENGTH_MARGIN = 0.5f;

constexpr auto EAVE_RATIO = 0.8f;

constexpr std::int32_t RING_SEGMENTS = 12;

constexpr auto BEAM_SIZE = 0.1524f;

constexpr auto FIRST_THIRD = 0.3333f;

constexpr auto SECOND_THIRD = 0.6f;

constexpr auto UPPER_FRACTION = 0.4f;

constexpr auto RUN_SHIFT = 0.7f;

constexpr auto beam_flags_lowered = SupportFlag::open_caps_for_lods;

constexpr auto beam_flags_inclined = SupportFlag::open_caps_for_lods | SupportFlag::absolute_roll;

constexpr std::int32_t beam_type = 4;

engine::Vector3<float> offset_from(engine::Vector3<float> const& origin, engine::Vector3<float> const& direction, float distance, bool backwards) {
    auto const step_x = distance * direction.x;
    auto const step_y = distance * direction.y;
    auto const step_z = distance * direction.z;
    if (backwards) {
        return {.x = origin.x - step_x, .y = origin.y - step_y, .z = origin.z - step_z};
    }
    return {.x = origin.x + step_x, .y = step_y + origin.y, .z = step_z + origin.z};
}

engine::Vector3<float> shifted_by(engine::Vector3<float> const& origin, engine::Vector3<float> const& shift) {
    return {.x = origin.x + shift.x, .y = origin.y + shift.y, .z = origin.z + shift.z};
}
}

SupportBeam* Supports::add_roof_beam(SupportFlag const* flags, std::uint32_t color, SupportNode* start, SupportNode* end,
                                         engine::Matrix4x3rm<float> const* frame) {
    SupportBeamFrames start_frames{};
    auto const start_position = start->position(&start_frames);
    SupportBeamFrames end_frames{};
    auto const end_position = end->position(&end_frames);
    engine::Vector3<float> const up = {.x = frame->rows[0][1], .y = frame->rows[1][1], .z = frame->rows[2][1]};
    auto const direction = engine::normalized(end_position - start_position);
    auto const alignment = std::fabs(engine::dot(up, direction));
    auto const base_flags = support_flags_from_properties(0) | *flags;
    if (alignment > 0x1.6a09e6p-1f) {
        auto const inclined_flags = base_flags | beam_flags_inclined;
        engine::Vector3<float> const axis = {.x = -frame->rows[0][2], .y = -frame->rows[1][2], .z = -frame->rows[2][2]};
        auto const roll = roll_search_down(&start_position, &end_position, &axis);
        return add_beam(start, end, beam_type, &inclined_flags, BEAM_SIZE, BEAM_SIZE, roll + engine::radians(90.0f), color);
    }
    auto const lowered_flags = base_flags | beam_flags_lowered;
    return add_beam(start, end, beam_type, &lowered_flags, BEAM_SIZE, BEAM_SIZE, 0.0f, color);
}

void Supports::build_roof_truss(SupportFlag const* flags, std::uint32_t color, StationLayout* layout,
                                  engine::Matrix4x3rm<float> const* frame, bool run_start, bool run_end, bool crossbeam, engine::Vector3<float>* first,
                                  engine::Vector3<float>* second, engine::Vector3<float>* third, engine::Vector3<float>* fourth, engine::Vector3<float>* fifth) {
    auto const node_flags = *flags;
    auto const apex = layout->roof_apex;
    auto const right = layout->right_roof_edge;
    auto const left = layout->left_roof_edge;
    auto const left_length = engine::length(apex - left) + LENGTH_MARGIN;
    auto const right_length = engine::length(right - apex) + LENGTH_MARGIN;
    auto const direction = engine::normalized(right - left);
    auto const larger_length = right_length < left_length ? left_length : right_length;
    auto const scaled_larger = larger_length * EAVE_RATIO;
    auto const smaller_length = left_length < right_length ? left_length : right_length;
    auto const scaled_smaller = smaller_length * 0.82f;
    auto const ridge_height = scaled_larger > scaled_smaller ? scaled_smaller : scaled_larger;
    auto const reach = std::min(ridge_height * EAVE_RATIO, 5.0f);
    auto const dome_height = ridge_height * ::sinf(::atan2f(reach, ridge_height));
    auto const ring_radius = dome_height * 0.85f;
    auto const left_end = offset_from(apex, direction, left_length, true);
    auto const left_ridge = offset_from(apex, direction, ridge_height, true);
    engine::Vector3<float> const raised = {.x = apex.x + 0.0f, .y = reach + apex.y, .z = 0.0f + apex.z};
    auto const right_ridge = offset_from(apex, direction, ridge_height, false);
    auto const right_end = offset_from(apex, direction, right_length, false);
    auto* const left_end_node = add_free_support_node(left_end, &node_flags);
    auto* const left_ridge_node = add_free_support_node(left_ridge, &node_flags);
    auto* const raised_node = add_free_support_node(raised, &node_flags);
    auto* const right_ridge_node = add_free_support_node(right_ridge, &node_flags);
    auto* const right_end_node = add_free_support_node(right_end, &node_flags);
    engine::Matrix4x3rm<float> leveled = *frame;
    if (std::fabs(leveled.rows[1][2]) < 0.9f) {
        auto const bank = ::atan2f(leveled.rows[1][0], leveled.rows[1][1]);
        auto const heading = ::atan2f(leveled.rows[0][2], leveled.rows[2][2]);
        auto const translation_x = leveled.rows[0][3];
        auto const translation_y = leveled.rows[1][3];
        auto const translation_z = leveled.rows[2][3];
        leveled.set_rotation_around_y(heading);
        leveled.rotate_locally_around_z(bank);
        leveled.rows[0][3] = translation_x;
        leveled.rows[1][3] = translation_y;
        leveled.rows[2][3] = translation_z;
    }
    auto const ring_point = [&](float x, float y) {
        engine::Vector3<float> const local = {.x = x, .y = y, .z = 0.0f};
        return shifted_by(apex, leveled.rotate_vector(local));
    };
    std::array<SupportNode*, RING_SEGMENTS + 1> ring;
    ring[0] = add_free_support_node(ring_point(-ring_radius, ring_radius * 0.0f), &node_flags);
    for (std::int32_t index = 0; index != RING_SEGMENTS; ++index) {
        auto const angle = static_cast<float>(static_cast<double>(static_cast<float>(index + 1) / 12.0f) * engine::radians(180.0));
        auto const sine = std::sin(angle);
        auto const cosine = std::cos(angle);
        auto const x = ring_radius * -cosine;
        auto const y = ring_radius * sine;
        ring[static_cast<std::size_t>(index) + 1] = add_free_support_node(ring_point(x, y), &node_flags);
        auto const beam_flags = node_flags;
        add_roof_beam(&beam_flags, color, ring[static_cast<std::size_t>(index)], ring[static_cast<std::size_t>(index) + 1], frame);
    }
    auto* const left_end_beam_node = left_end_node;
    auto* const left_ridge_beam_node = left_ridge_node;
    auto* const raised_beam_node = raised_node;
    auto* const right_ridge_beam_node = right_ridge_node;
    auto* const right_end_beam_node = right_end_node;
    auto const connect = [&](SupportNode* start, SupportNode* end) {
        auto const beam_flags = node_flags;
        return add_roof_beam(&beam_flags, color, start, end, frame);
    };
    connect(left_end_beam_node, left_ridge_beam_node);
    connect(left_ridge_beam_node, ring[0]);
    if (crossbeam) {
        connect(ring[0], ring[RING_SEGMENTS]);
    }
    connect(ring[RING_SEGMENTS], right_ridge_beam_node);
    connect(right_ridge_beam_node, right_end_beam_node);
    auto* const first_beam = connect(left_ridge_beam_node, raised_beam_node);
    auto* const first_node = added_beam_node(first_beam, FIRST_THIRD);
    auto* const second_node = added_beam_node(first_beam, SECOND_THIRD);
    auto* const second_beam = connect(right_ridge_beam_node, raised_beam_node);
    auto* const third_node = added_beam_node(second_beam, FIRST_THIRD);
    auto* const fourth_node = added_beam_node(second_beam, SECOND_THIRD);
    connect(ring[0], first_node);
    connect(ring[RING_SEGMENTS], third_node);
    auto* const third_beam = connect(left_end_beam_node, first_node);
    auto* const fifth_node = added_beam_node(third_beam, UPPER_FRACTION);
    auto* const fourth_beam = connect(right_end_beam_node, third_node);
    auto* const sixth_node = added_beam_node(fourth_beam, UPPER_FRACTION);
    connect(left_ridge_beam_node, fifth_node);
    connect(right_ridge_beam_node, sixth_node);
    connect(ring[6], raised_beam_node);
    connect(ring[3], second_node);
    connect(ring[9], fourth_node);
    *first = left_end_node->free_position;
    SupportBeamFrames first_frames{};
    *second = first_node->position(&first_frames);
    *third = raised_node->free_position;
    SupportBeamFrames third_frames{};
    *fourth = third_node->position(&third_frames);
    *fifth = right_end_node->free_position;
    auto const shift_z = run_start ? RUN_SHIFT : (run_end ? -RUN_SHIFT : 0.0f);
    engine::Vector3<float> const shift = {.x = 0.0f, .y = 0.1016f, .z = shift_z};
    auto const rotated = frame->rotate_vector(shift);
    auto const apply = [&rotated](engine::Vector3<float>* position) {
        position->x = rotated.x + position->x;
        position->y = rotated.y + position->y;
        position->z = rotated.z + position->z;
    };
    apply(first);
    apply(second);
    apply(third);
    apply(fourth);
    apply(fifth);
}

namespace {
constexpr auto free_node_flags = static_cast<SupportFlag>(0x44000000);

constexpr auto wall_beam_unproven_flags = static_cast<SupportFlag>(0x64000000);

constexpr auto wall_beam_flags = wall_beam_unproven_flags | SupportFlag::open_start_cap | SupportFlag::open_end_cap | SupportFlag::absolute_roll | SupportFlag::open_caps_for_lods;

constexpr auto RAIL_SIZE = 0.045f;

constexpr auto END_EXTENSION_LENGTH = 0.11f;

constexpr std::int32_t post_beam_type = 1;

constexpr std::int32_t top_beam_type = 5;

bool touches_point(WallGraph const* graph, std::size_t index) {
    for (auto const& edge : graph->edges) {
        if (index == static_cast<std::uint32_t>(edge.first) || index == static_cast<std::uint32_t>(edge.second)) {
            return true;
        }
    }
    return false;
}
}

void Supports::build_wall_supports(WallGraph const* graph, std::uint32_t color) {
    auto const level_first = support_flags_from_properties(0);
    auto const level_second = support_flags_from_properties(0);
    auto const slot_post = support_flags_from_lod(2);
    auto const slot_fence = support_flags_from_lod(4);
    auto const slot_rail = support_flags_from_lod(4);
    auto const slot_strut = support_flags_from_lod(4);
    auto const slot_top = support_flags_from_lod(2);
    std::vector<SupportFreeNode*> rail_nodes;
    std::vector<SupportFreeNode*> bar_nodes;
    std::vector<SupportFreeNode*> top_nodes;
    auto const point_count = graph->points.size();
    ASSERT(point_count < std::size_t(INT32_MAX));
    SupportFlag const post_flags = (level_second | slot_post) | (wall_beam_flags & ~SupportFlag::open_end_cap);
    SupportFlag const fence_flags = (level_second | slot_fence) | wall_beam_flags;
    for (std::size_t index = 0; index < point_count; ++index) {
        auto const& point = graph->points.data()[index];
        auto* const lower = add_free_node_at(engine::raised(point.position, -0.06f), free_node_flags);
        auto* const fence = add_free_node_at(engine::raised(point.position, 0.91f), free_node_flags);
        auto* const top = add_free_node_at(engine::raised(point.position, 1.0f), free_node_flags);
        top_nodes.push_back(top);
        auto const unconnected = !touches_point(graph, index);
        auto* const rail = add_free_node_at(engine::raised(point.position, 0.13f), free_node_flags);
        auto* const bar = add_free_node_at(engine::raised(point.position, 0.86f), free_node_flags);
        rail_nodes.push_back(rail);
        bar_nodes.push_back(bar);
        if (unconnected || !point.has_post) {
            continue;
        }
        add_beam(lower, fence, post_beam_type, &post_flags, 0.055f, 0.0f, 0.0f, color);
        add_beam(fence, top, post_beam_type, &fence_flags, 0.025f, 0.0f, 0.0f, color);
    }
    if (graph->edges.empty()) {
        return;
    }
    SupportFlag const rail_flags = (level_first | slot_rail) | (wall_beam_flags & ~SupportFlag::absolute_roll);
    SupportFlag const strut_flags = (level_second | slot_strut) | wall_beam_flags;
    SupportFlag const top_flags = (level_first | slot_top) | wall_beam_unproven_flags | SupportFlag::open_caps_for_lods;
    for (auto const& edge : graph->edges) {
        auto const first = edge.first;
        auto const second = edge.second;
        auto* const rail_beam = add_beam(rail_nodes.data()[first], rail_nodes.data()[second], post_beam_type, &rail_flags,
                                         RAIL_SIZE, 0.0f, 0.0f, color);
        auto* const bar_first = bar_nodes.data()[first];
        auto* const bar_second = bar_nodes.data()[second];
        auto* const bar_beam = add_beam(bar_first, bar_second, post_beam_type, &rail_flags, RAIL_SIZE, 0.0f, 0.0f, color);
        auto* const top_beam = add_beam(top_nodes.data()[first], top_nodes.data()[second], top_beam_type, &top_flags,
                                        0.075f, 0.0375f, 0.0f, color);
        auto const first_end = graph->is_single_edge_end(first);
        auto const second_end = graph->is_single_edge_end(second);
        if (first_end) {
            top_beam->start_extension = END_EXTENSION_LENGTH;
        }
        if (second_end) {
            top_beam->end_extension = END_EXTENSION_LENGTH;
        }
        auto const delta_x = bar_first->free_position.x - bar_second->free_position.x;
        auto const squared_x = delta_x * delta_x;
        auto const delta_z = bar_first->free_position.z - bar_second->free_position.z;
        auto const squared_z = delta_z * delta_z;
        auto const length = std::sqrt(squared_x + squared_z);
        if (!(length >= 0x1p-22f)) {
            continue;
        }
        auto const wide_length = static_cast<double>(length);
        auto const count = segment_count(SegmentRounding::nearest, wide_length, 0x1.99999ap-3);
        if (count < 2) {
            continue;
        }
        for (std::int32_t step = 1; step != count; ++step) {
            auto const boundary = segment_boundary_position(step, count, wide_length, wide_length, 0.0, wide_length);
            auto const relative = static_cast<float>(boundary / wide_length);
            auto* const first_node = added_beam_node(rail_beam, relative);
            auto* const second_node = added_beam_node(bar_beam, relative);
            add_beam(first_node, second_node, post_beam_type, &strut_flags, 0.04f, 0.0f, 0.0f, color);
        }
    }
}

SupportFreeNode* Supports::free_node_at(std::int64_t index) const {
    auto const size = free_nodes.size();
    ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(index), size);
    return free_nodes[index].get();
}

SupportBeam* Supports::beam_at(std::size_t index, std::size_t size) const {
    ASSERT_VECTOR_INDEX(index, size);
    return beams[index].get();
}

namespace {
engine::Vector3<float> frame_axis(engine::Matrix4x3rm<float> const& frame) {
    return {.x = frame.rows[0][1], .y = frame.rows[1][1], .z = frame.rows[2][1]};
}
}

void Supports::add_table_beam(SupportFreeNode* start, SupportFreeNode* end, SupportFlag flags, float first_size, float second_size,
                                engine::Matrix4x3rm<float> const& frame, std::uint32_t color) {
    SupportBeamFrames frames;
    auto const start_position = start->position(&frames);
    auto const end_position = end->position(&frames);
    auto const axis = frame_axis(frame);
    auto const roll = roll_search_up(&start_position, &end_position, &axis);
    add_beam(start, end, beam_type, &flags, first_size, second_size, roll, color);
}

std::int32_t Supports::add_support_beam(bool allow_parallel_beam, BeamNode const* start, BeamNode const* end, bool clamp_rail_index, BeamType type,
                                          SupportFlag const* flags, std::uint32_t color, float first_size, float second_size, float roll) {
    auto const count = static_cast<std::uint32_t>(beams.size());
    SupportFlag beam_flags = *flags;
    auto const handle_from_beam_node = [](BeamNode const& node) {
        return SupportHandle{.type = node.type,
                             .index = static_cast<std::int32_t>(node.parameters[0]),
                             .sub_index = static_cast<std::int32_t>(node.parameters[1]),
                             .rail_index = static_cast<std::int32_t>(node.parameters[2])};
    };
    auto const start_handle = handle_from_beam_node(*start);
    auto const end_handle = handle_from_beam_node(*end);
    auto const inserted = insert_beam(allow_parallel_beam, static_cast<std::int32_t>(count), &start_handle, &end_handle, clamp_rail_index, type,
                                      &beam_flags, first_size, second_size, roll, color, nullptr);
    return inserted ? static_cast<std::int32_t>(count) : -1;
}

SupportBeam* Supports::add_beam(SupportNode* start, SupportNode* end, std::int32_t type, SupportFlag const* flags, float first_size,
                                    float second_size, float roll, std::uint32_t color) {
    auto const start_handle = to_handle(start);
    auto const end_handle = to_handle(end);
    SupportFlag beam_flags = *flags;
    auto const count = beams.size();
    auto const inserted = insert_beam(true, static_cast<std::int32_t>(count), &start_handle, &end_handle, true, static_cast<BeamType>(type),
                                      &beam_flags, first_size, second_size, roll, color, nullptr);
    if (!inserted || static_cast<std::int32_t>(count) == -1) {
        return nullptr;
    }
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(count)));
    ASSERT_VECTOR_INDEX(index, beams.size());
    return beams[index].get();
}

namespace {
constexpr auto skipped_flag = static_cast<SupportFlag>(0x80000);

constexpr float CELL_SIZE = 12.0f;

constexpr float HALF = 0.5f;

struct SupportCell {
    std::int32_t x;
    std::int32_t y;
    std::int32_t z;

    bool operator<(SupportCell const& other) const {
        if (x != other.x) {
            return x < other.x;
        }
        if (y != other.y) {
            return y < other.y;
        }
        return z < other.z;
    }
};
}

void Supports::build_beams(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table,
                             CoasterStyleSettings* style_settings, NLCoaster* owner) {
    auto const beam_count = static_cast<std::int64_t>(static_cast<std::int32_t>(beams.size()));
    auto const total = static_cast<std::uint64_t>(beam_count + static_cast<std::int64_t>(generated_beams.size()));
    std::map<SupportCell, std::vector<SupportBeam*>> cells;
    std::vector<SupportBeam*> individual_beams;
    std::vector<std::vector<SupportBeam*>> chains;
    individual_beams.reserve(total);
    for (std::uint64_t index = 0; index != total; ++index) {
        SupportBeam* beam = nullptr;
        if (index < static_cast<std::uint64_t>(beam_count)) {
            auto const position = static_cast<std::int64_t>(static_cast<std::int32_t>(index));
            auto const size = beams.size();
            ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(position), size);
            beam = beams[static_cast<std::size_t>(position)].get();
        } else {
            auto const position = index - static_cast<std::uint64_t>(beam_count);
            auto const size = generated_beams.size();
            ASSERT_VECTOR_INDEX(position, size);
            beam = generated_beams[position].get();
        }
        if (has_flag(beam->flags, skipped_flag)) {
            continue;
        }
        auto const type = beam->type;
        if (type == BeamType::none || type == BeamType::wooden_catwalk || type == BeamType::steel_spine || type > BeamType::hollow_beam) {
            individual_beams.push_back(beam);
            continue;
        }
        engine::Vector3<float> start;
        engine::Vector3<float> end;
        SupportBeamFrames frames;
        beam->end_positions(start, end, &frames, nullptr, nullptr);
        auto const half_z = (end.z - start.z) * HALF;
        auto const middle_z = start.z + half_z;
        auto const half_x = (end.x - start.x) * HALF;
        auto const half_y = (end.y - start.y) * HALF;
        auto const middle_x = start.x + half_x;
        auto const middle_y = start.y + half_y;
        SupportCell const cell = {
            .x = static_cast<std::int32_t>(std::floor(middle_x / CELL_SIZE)),
            .y = static_cast<std::int32_t>(std::floor(middle_y / CELL_SIZE)),
            .z = static_cast<std::int32_t>(std::floor(middle_z / CELL_SIZE)),
        };
        cells[cell].push_back(beam);
    }
    chains.reserve(total - individual_beams.size());
    std::vector<SupportBeam*> run;
    for (auto& entry : cells) {
        auto& cell_beams = entry.second;
        if (cell_beams.empty()) {
            continue;
        }
        std::sort(cell_beams.begin(), cell_beams.end(), support_beam_precedes);
        auto* current = cell_beams[0];
        run.push_back(current);
        for (std::size_t position = 1; position < cell_beams.size(); ++position) {
            auto* const previous = current;
            current = cell_beams[position];
            if (support_beam_precedes(current, previous) || support_beam_precedes(previous, current)) {
                if (!run.empty()) {
                    chains.push_back(run);
                }
                run.clear();
            }
            run.push_back(current);
        }
        if (!run.empty()) {
            chains.push_back(run);
            run.clear();
        }
    }
    FinalRenderModule first_module;
    FinalRenderModule second_module;
    auto const step_total = chains.size() + individual_beams.size();
    for (auto const& chain : chains) {
        auto step = job_state->begin_progress_step(step_total);
        step.set(1, nullptr);
        if (chain.empty()) {
            continue;
        }
        first_module.reset();
        build_beam_module(render_entities, job_state, table, style_settings, chain[0], &first_module, owner);
        for (std::size_t position = 1; position < chain.size(); ++position) {
            second_module.reset();
            build_beam_module(render_entities, job_state, table, style_settings, chain[position], &second_module, owner);
            if (!first_module.merge_if_equal(&second_module)) {
                build_support_module_object(render_entities, job_state, table, &second_module, owner);
            }
        }
        second_module.reset();
        build_support_module_object(render_entities, job_state, table, &first_module, owner);
        first_module.reset();
    }
    for (auto* const beam : individual_beams) {
        auto step = job_state->begin_progress_step(step_total);
        step.set(1, nullptr);
        build_beam_module(render_entities, job_state, table, style_settings, beam, nullptr, owner);
    }
}

SupportBeam* Supports::checked_beam(std::int32_t index) const {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, beams.size());
    return beams[position].get();
}

void Supports::build_footers(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table,
                               CoasterStyleSettings* style_settings) {
    auto const footer_count = static_cast<std::uint64_t>(footer_nodes.size());
    auto const generated_count = static_cast<std::int64_t>(generated_footer_nodes.size());
    auto const total = static_cast<std::uint64_t>(generated_count + static_cast<std::int32_t>(footer_count));
    if (static_cast<std::int32_t>(footer_count) >= 1) {
        for (std::uint64_t position = 0; position != (footer_count & 0xffffffff); ++position) {
            auto step = job_state->begin_progress_step(total);
            step.set(1, nullptr);
            auto const size = footer_nodes.size();
            ASSERT_VECTOR_INDEX(position, size);
            build_support_footer(render_entities, job_state, table, style_settings, footer_nodes[position].get());
        }
    }
    if (generated_footer_nodes.empty()) {
        return;
    }
    auto const remaining = static_cast<std::uint64_t>(generated_footer_nodes.size());
    for (std::uint64_t position = 0; position != remaining; ++position) {
        auto step = job_state->begin_progress_step(total);
        step.set(1, nullptr);
        auto const size = generated_footer_nodes.size();
        ASSERT_VECTOR_INDEX(position, size);
        build_support_footer(render_entities, job_state, table, style_settings, generated_footer_nodes[position].get());
    }
}

SupportRailConnector* Supports::add_rail_connector(std::int32_t prefab_index, std::int32_t kind, std::uint32_t properties, std::uint32_t color,
                                                       float size, engine::Matrix4x3rm<double> const* frame, CustomTrack* track,
                                                       double const* step_coord, bool dims_tunnel) {
    if (prefab_index < 0 && prefab_index != -2) {
        return nullptr;
    }
    PrefabNodeData data;
    data.size = 1.0;
    data.kind = static_cast<std::uint32_t>(kind);
    data.size = static_cast<double>(size);
    auto connector = std::make_unique<SupportRailConnector>(&data, properties, color, dims_tunnel);
    connector->set_prefab_index(prefab_index);
    connector->owner_track = track;
    connector->track_position = *step_coord;
    connector->update_placement(coaster, frame, track, step_coord);
    return attachments.emplace_back(std::move(connector)).get();
}

void Supports::build_rail_connectors(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table,
                                       NLCoaster* owner) {
    auto const track_count = owner->custom_tracks.size();
    if (static_cast<std::int32_t>(track_count) >= 1) {
        for (std::uint64_t track_position = 0; track_position != (track_count & 0xffffffff); ++track_position) {
            auto const& tracks = owner->custom_tracks;
            ASSERT_VECTOR_INDEX(track_position, tracks.size());
            auto* const track = tracks[track_position].get();
            auto const point_count = track->support_track_point_count();
            if (point_count < 1) {
                continue;
            }
            for (std::int32_t point_index = 0; point_index != point_count; ++point_index) {
                auto* const point = track->support_track_point(point_index);
                auto* const connector = point->rail_connector.get();
                if (connector == nullptr) {
                    continue;
                }
                auto const coord = track->step_coord_from_vertex_span_position(point->vertex_span_position);
                auto* const segment = track->segmentation.segment_at(coord);
                float value = 1.0f;
                bool applied = false;
                if (has_flag(connector->flags, SupportFlag::dims_tunnel)) {
                    value = engine::srgb_to_linear(0.135f);
                    applied = true;
                } else if (segment != nullptr && segment->settings.has_tunnel()) {
                    auto const attribute_coord = track->step_coord_from_vertex_span_position(point->vertex_span_position);
                    track->four_dimensional_parameter_and_sky_light_factor_at(nullptr, &value, attribute_coord);
                    applied = true;
                }
                build_support_rail_connector(render_entities, job_state, table, connector, applied, owner, value);
            }
        }
    }
    auto* const supports = owner->supports.get();
    auto const attachment_count = supports->attachments.size();
    if (attachment_count == 0) {
        return;
    }
    float value = 1.0f;
    for (std::uint64_t position = 0; position != attachment_count; ++position) {
        auto const size = supports->attachments.size();
        ASSERT_VECTOR_INDEX(position, size);
        auto* const connector = supports->attachments[position].get();
        if (connector == nullptr) {
            build_support_rail_connector(render_entities, job_state, table, connector, false, owner, value);
            continue;
        }
        value = 1.0f;
        auto applied = false;
        if (has_flag(connector->flags, SupportFlag::dims_tunnel)) {
            value = engine::srgb_to_linear(0.135f);
            applied = true;
        } else if (auto const* const owner_track = connector->owner_track; owner_track != nullptr) {
            auto const coord = StepCoord{.value = connector->track_position};
            auto* const segment = owner_track->segmentation.segment_at(coord);
            if (segment != nullptr && segment->settings.has_tunnel()) {
                applied = true;
                auto const index = owner->index_of_base_track(owner_track);
                if (index != -1) {
                    auto const track_total = owner->tracks.size();
                    auto const track_slot = static_cast<std::size_t>(static_cast<std::int64_t>(index));
                    ASSERT_VECTOR_INDEX(track_slot, track_total);
                    owner->tracks[track_slot].step_attributes_at(coord, nullptr, &value);
                }
            }
        }
        build_support_rail_connector(render_entities, job_state, table, connector, applied, owner, value);
    }
}

void Supports::collect_selected_beam_nodes(std::vector<Support*>& selected) {
    auto const pick_object_count = pick_objects.size();
    for (std::uint64_t pick_index = 0; pick_index != pick_object_count; ++pick_index) {
        ASSERT_VECTOR_INDEX(pick_index, pick_objects.size());
        auto* const pick = static_cast<SupportBeamNodesPickObject*>(pick_objects[pick_index].get());
        if (pick->beam == nullptr) {
            continue;
        }
        auto const count = static_cast<std::int32_t>(pick->beam->beam_nodes.size());
        if (count < 1) {
            continue;
        }
        for (std::uint64_t node_index = 0; node_index != static_cast<std::uint32_t>(count); ++node_index) {
            auto* const beam = pick->beam;
            ASSERT_VECTOR_INDEX(node_index, beam->beam_nodes.size());
            auto* const node = beam->beam_nodes[node_index].get();
            if (node->selected) {
                selected.push_back(node);
            }
        }
    }
}

namespace {
constexpr float SMALL_LENGTH = 0x1p-22f;

constexpr auto not_mergeable_flag = static_cast<SupportFlag>(0x80000);

constexpr auto merged_flags_mask = ~(SupportFlag::level_of_detail | SupportFlag::open_caps_for_lods);

constexpr std::uint32_t limit_value_mask = 6;

constexpr std::uint32_t LIMIT_VALUE_UNRESTRICTED = 8;

enum class SupportLod {
    none = 0,
    high = 1,
    medium = 2,
    low = 3,
    lowest = 4,
    all = 7,
};

enum class BeamMergeCase {
    none,
    start_to_end,
    start_to_start,
    end_to_end,
    end_to_start,
};

struct JointRule {
    bool restricted = true;
    std::uint32_t value = 0;
};

struct MergeCase {
    BeamMergeCase code = BeamMergeCase::none;
    SupportNode* shared_node = nullptr;
    bool toward_start = false;
    bool opposed = false;
    engine::Vector3<float> merged;
    engine::Vector3<float> second_start;
    engine::Vector3<float> second_end;
};

bool plain_beam(SupportBeam const* beam) {
    if (beam->offset.x != 0) {
        return false;
    }
    if (beam->offset.y != 0) {
        return false;
    }
    if (beam->start_height_offset != beam->end_height_offset) {
        return false;
    }
    return !(beam->start_extension != 0 && beam->end_extension != 0);
}

bool flange_node_at(SupportBeam const* beam, float relative_position) {
    for (auto const& node : beam->beam_nodes) {
        if (node->node_type == BeamNodeType::flange && node->relative_position == relative_position) {
            return true;
        }
    }
    return false;
}

bool compatible_beams(SupportBeam const* first, SupportBeam const* second) {
    if (first->size.x != second->size.x) {
        return false;
    }
    if (first->size.y != second->size.y) {
        return false;
    }
    if (first->second_pick_object != second->second_pick_object) {
        return false;
    }
    if (first->cache_index != second->cache_index) {
        return false;
    }
    if (has_flag(first->flags, not_mergeable_flag) || has_flag(second->flags, not_mergeable_flag)) {
        return false;
    }
    auto const first_absolute = (first->flags & SupportFlag::roll_mode) == SupportFlag::absolute_roll;
    auto const second_absolute = (second->flags & SupportFlag::roll_mode) == SupportFlag::absolute_roll;
    if (!first_absolute == second_absolute) {
        return false;
    }
    SupportFlag const first_flags = first->flags;
    SupportFlag const second_flags = second->flags;
    auto const properties = support_prefab_properties(&first_flags);
    if (properties != support_prefab_properties(&second_flags)) {
        return false;
    }
    return first->color_index == second->color_index || properties != 0;
}

std::optional<MergeCase> classify_merge(SupportBeam const* first, SupportBeam const* second, engine::Vector3<float> const& first_start,
                                        engine::Vector3<float> const& first_end, SupportBeamFrames* frames) {
    auto* const first_start_node = first->start_node;
    auto* const first_end_node = first->end_node;
    auto* const second_start_node = second->start_node;
    auto* const second_end_node = second->end_node;
    MergeCase merge_case;
    auto const second_positions = [&] {
        second->end_positions(merge_case.second_start, merge_case.second_end, frames, nullptr, nullptr);
    };
    if (second_start_node == first_start_node) {
        if (flange_node_at(first, 0.0f) || flange_node_at(second, 0.0f)) {
            return std::nullopt;
        }
        if (first->start_extension != 0 || second->start_extension != 0) {
            return std::nullopt;
        }
        second_positions();
        merge_case.merged = merge_case.second_end - first_end;
        merge_case.code = BeamMergeCase::start_to_end;
        merge_case.shared_node = first_start_node;
        merge_case.toward_start = true;
        return merge_case;
    }
    if (second_end_node == first_start_node) {
        if (flange_node_at(first, 0.0f) || flange_node_at(second, 1.0f)) {
            return std::nullopt;
        }
        if (first->start_extension != 0 || second->end_extension != 0) {
            return std::nullopt;
        }
        second_positions();
        merge_case.merged = merge_case.second_start - first_end;
        merge_case.code = BeamMergeCase::start_to_start;
        merge_case.shared_node = first_start_node;
        merge_case.toward_start = true;
        return merge_case;
    }
    if (second_start_node == first_end_node) {
        if (flange_node_at(first, 1.0f) || flange_node_at(second, 0.0f)) {
            return std::nullopt;
        }
        if (first->end_extension != 0 || second->start_extension != 0) {
            return std::nullopt;
        }
        second_positions();
        merge_case.merged = merge_case.second_end - first_start;
        merge_case.code = BeamMergeCase::end_to_end;
        merge_case.shared_node = first_end_node;
        return merge_case;
    }
    if (second_end_node != first_end_node) {
        return std::nullopt;
    }
    if (flange_node_at(first, 1.0f) || flange_node_at(second, 1.0f)) {
        return std::nullopt;
    }
    if (first->end_extension != 0 || second->end_extension != 0) {
        return std::nullopt;
    }
    second_positions();
    merge_case.merged = merge_case.second_start - first_start;
    merge_case.code = BeamMergeCase::end_to_start;
    merge_case.shared_node = first_end_node;
    merge_case.opposed = true;
    return merge_case;
}

SupportLod beam_lod(SupportBeam const* beam) {
    return static_cast<SupportLod>(beam->group());
}

std::optional<JointRule> joint_rule(SupportBeam const* first, SupportBeam const* second, float length) {
    auto const first_lod = beam_lod(first);
    if (first_lod == SupportLod::none) {
        return JointRule{};
    }
    auto const second_lod = beam_lod(second);
    if (second_lod == SupportLod::none) {
        return JointRule{};
    }
    if (first_lod == SupportLod::high || second_lod == SupportLod::high) {
        if (!(length < 25.0f)) {
            return std::nullopt;
        }
        return JointRule{.restricted = true, .value = 2};
    }
    if (first_lod == SupportLod::medium || second_lod == SupportLod::medium) {
        if (!(length < 20.0f)) {
            return std::nullopt;
        }
        return JointRule{.restricted = true, .value = 4};
    }
    if (first_lod == SupportLod::low || second_lod == SupportLod::low) {
        if (!(length < 15.0f)) {
            return std::nullopt;
        }
        return JointRule{.restricted = true, .value = 6};
    }
    if (first_lod == SupportLod::lowest || second_lod == SupportLod::lowest) {
        if (!(length < 10.0f)) {
            return std::nullopt;
        }
        return JointRule{.restricted = false, .value = LIMIT_VALUE_UNRESTRICTED};
    }
    return JointRule{};
}

SupportBeamNode* beam_node_at(SupportBeam const* beam, std::int64_t index) {
    auto const size = beam->beam_nodes.size();
    ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(index), size);
    return beam->beam_nodes[index].get();
}

void redirect_beam_ends(SupportBeam* beam, SupportNode const* replaced, SupportNode* replacement) {
    if (beam->start_node == replaced) {
        beam->start_node = replacement;
        if (beam->end_node == replaced) {
            beam->end_node = replacement;
        }
        return;
    }
    if (beam->end_node == replaced) {
        beam->end_node = replacement;
    }
}
}

bool Supports::graph_connects(std::vector<Support*>& pending_supports, SupportBeam* from, SupportBeam const* target) {
    pending_supports.clear();
    pending_supports.push_back(from);
    while (!pending_supports.empty()) {
        auto* const support = pending_supports.back();
        pending_supports.pop_back();
        auto const* const beam = support->query_as_beam();
        if (beam != nullptr) {
            if (beam == target) {
                return true;
            }
            pending_supports.push_back(beam->start_node);
            pending_supports.push_back(beam->end_node);
            continue;
        }
        auto const* const node = support->query_as_node();
        if (node == nullptr) {
            continue;
        }
        auto const* const beam_node = node->query_as_beam_node();
        if (beam_node == nullptr) {
            continue;
        }
        pending_supports.push_back(beam_node->owner_beam);
    }
    return false;
}

void Supports::update_restored_beams(engine::JobState* job_state, std::vector<std::unique_ptr<SupportBeam>>* beams) {
    std::vector<SupportBeam*> affected_beams;
    std::vector<Support*> pending_supports;
    auto step = job_state->begin_progress_step(static_cast<std::uint64_t>(beams->size()));
    std::uint64_t completed_merges = 0;
    SupportBeamFrames frames;
    engine::Vector3<float> first_start;
    engine::Vector3<float> first_end;
    while (!beams->empty()) {
        auto merged_in_pass = false;
        std::uint64_t first_index = 0;
        do {
            auto* const first = (*beams)[first_index].get();
            auto merged = false;
            if (plain_beam(first)) {
                first->end_positions(first_start, first_end, &frames, nullptr, nullptr);
                auto second_index = first_index + 1;
                {
                    auto first_delta = first_end - first_start;
                    while (second_index < beams->size()) {
                        auto* const second = (*beams)[second_index].get();
                        auto* const first_start_node = first->start_node;
                        auto* const first_end_node = first->end_node;
                        if (first->type != second->type) {
                            ++second_index;
                            continue;
                        }
                        auto* const second_start_node = second->start_node;
                        auto* const second_end_node = second->end_node;
                        if (second_start_node != first_start_node && second_start_node != first_end_node && second_end_node != first_start_node &&
                            second_end_node != first_end_node) {
                            ++second_index;
                            continue;
                        }
                        if (!plain_beam(second) || first->start_height_offset != second->start_height_offset || !compatible_beams(first, second)) {
                            ++second_index;
                            continue;
                        }
                        auto merge_case = classify_merge(first, second, first_start, first_end, &frames);
                        if (!merge_case) {
                            ++second_index;
                            continue;
                        }
                        auto const roll_negated = second_start_node == first_start_node || merge_case->opposed;
                        auto const second_roll = roll_negated ? -second->roll : second->roll;
                        auto const roll_difference = engine::wrap_radians(static_cast<double>(first->roll - second_roll), true);
                        if (!(std::fabs(roll_difference) <= 0x1.c9871p-11)) {
                            ++second_index;
                            continue;
                        }
                        engine::Vector3<float> direction_to_shared = {
                            .x = merge_case->toward_start ? -first_delta.x : first_delta.x,
                            .y = merge_case->toward_start ? -first_delta.y : first_delta.y,
                            .z = merge_case->toward_start ? -first_delta.z : first_delta.z,
                        };
                        auto merged_unit = merge_case->merged;
                        auto const merged_length = engine::normalize(merged_unit);
                        auto direction_unit = direction_to_shared;
                        auto const direction_length = engine::normalize(direction_unit);
                        auto const angle = engine::angle_between(merged_unit, direction_unit, true);
                        float parameter;
                        auto const distance_squared = engine::squared_distance_to_segment(direction_to_shared, {}, merge_case->merged, parameter);
                        auto const second_delta = merge_case->second_end - merge_case->second_start;
                        auto const second_length_squared = engine::dot(second_delta, second_delta);
                        auto const angle_single = static_cast<float>(angle);
                        auto const distance = std::sqrt(distance_squared);
                        auto const first_tolerance = first->merge_deviation;
                        auto const second_tolerance = second->merge_deviation;
                        auto const tolerance = distance + (first_tolerance < second_tolerance ? second_tolerance : first_tolerance);
                        auto const aligned = merged_length >= SMALL_LENGTH && direction_length >= SMALL_LENGTH && angle_single <= 0.008726646f &&
                                             tolerance <= 0.02f;
                        if (!aligned) {
                            auto const first_has_length = !(direction_length <= SMALL_LENGTH);
                            auto const second_is_point = second_length_squared <= SMALL_LENGTH;
                            if (first_has_length != second_is_point) {
                                ++second_index;
                                continue;
                            }
                        }
                        auto const rule = joint_rule(first, second, merged_length);
                        if (!rule) {
                            ++second_index;
                            continue;
                        }
                        if (static_cast<std::uint32_t>(first->beam_nodes.size()) != 0) {
                            if (graph_connects(pending_supports, second, first)) {
                                ++second_index;
                                continue;
                            }
                        }
                        if (static_cast<std::uint32_t>(second->beam_nodes.size()) != 0) {
                            if (graph_connects(pending_supports, first, second)) {
                                ++second_index;
                                continue;
                            }
                        }
                        affected_beams.clear();
                        auto connected = false;
                        auto const beam_count = beams->size();
                        for (std::uint64_t other_index = 0; other_index < beam_count; ++other_index) {
                            if (other_index == first_index || other_index == second_index) {
                                continue;
                            }
                            auto* const other = (*beams)[other_index].get();
                            if (other->start_node != merge_case->shared_node && other->end_node != merge_case->shared_node) {
                                continue;
                            }
                            if (static_cast<std::uint32_t>(other->beam_nodes.size()) != 0) {
                                if (graph_connects(pending_supports, second, other)) {
                                    connected = true;
                                    break;
                                }
                                if (static_cast<std::uint32_t>(other->beam_nodes.size()) != 0) {
                                    if (graph_connects(pending_supports, first, other)) {
                                        connected = true;
                                        break;
                                    }
                                }
                            }
                            affected_beams.push_back(other);
                        }
                        if (connected) {
                            ++second_index;
                            continue;
                        }
                        SupportFlag const second_flags = second->flags;
                        switch (merge_case->code) {
                        case BeamMergeCase::start_to_end:
                            first->start_node = second_end_node;
                            first->flags = with_flag(first->flags, SupportFlag::open_start_cap, has_flag(second_flags, SupportFlag::open_end_cap));
                            first->start_extension = second->end_extension;
                            break;
                        case BeamMergeCase::start_to_start:
                            first->start_node = second_start_node;
                            first->flags = with_flag(first->flags, SupportFlag::open_start_cap, has_flag(second_flags, SupportFlag::open_start_cap));
                            first->start_extension = second->start_extension;
                            break;
                        case BeamMergeCase::end_to_end:
                            first->end_node = second_end_node;
                            first->flags = with_flag(first->flags, SupportFlag::open_end_cap, has_flag(second_flags, SupportFlag::open_end_cap));
                            first->end_extension = second->end_extension;
                            break;
                        case BeamMergeCase::end_to_start:
                            first->end_node = second_start_node;
                            first->flags = with_flag(first->flags, SupportFlag::open_end_cap, has_flag(second_flags, SupportFlag::open_start_cap));
                            first->end_extension = second->start_extension;
                            break;
                        default:
                            ASSERT(false);
                        }
                        auto const second_length = std::sqrt(second_length_squared);
                        auto const total_length = second_length + direction_length;
                        float split_fraction = 0;
                        if (total_length >= SMALL_LENGTH) {
                            auto const ratio = merge_case->code >= BeamMergeCase::end_to_end ? direction_length / total_length : second_length / total_length;
                            split_fraction = engine::unit_clamped(ratio);
                        }
                        auto const first_offset = merge_case->toward_start ? second_length : -0.0f;
                        for (auto const& node : first->beam_nodes) {
                            float position = 0;
                            if (total_length >= SMALL_LENGTH) {
                                position = direction_length * node->relative_position;
                                position = first_offset + position;
                                position = position / total_length;
                                position = engine::unit_clamped(position);
                            }
                            node->relative_position = engine::unit_clamped(position);
                            node->mark_nodes_changed();
                        }
                        if (static_cast<std::int32_t>(second->beam_nodes.size()) >= 1) {
                            for (std::uint64_t node_index = 0; node_index != (second->beam_nodes.size() & 0xffffffff); ++node_index) {
                                auto* const second_node = beam_node_at(second, static_cast<std::int64_t>(node_index));
                                auto const node_position = second_node->relative_position;
                                float offset_along = 0;
                                switch (merge_case->code) {
                                case BeamMergeCase::start_to_end:
                                    offset_along = second_length * (1.0f - node_position);
                                    break;
                                case BeamMergeCase::start_to_start:
                                    offset_along = second_length * node_position;
                                    break;
                                case BeamMergeCase::end_to_end:
                                    offset_along = node_position * second_length + direction_length;
                                    break;
                                case BeamMergeCase::end_to_start:
                                    offset_along = (1.0f - node_position) * second_length + direction_length;
                                    break;
                                default:
                                    break;
                                }
                                float relative = 0;
                                if (total_length >= SMALL_LENGTH) {
                                    relative = engine::unit_clamped(offset_along / total_length);
                                }
                                auto const added = static_cast<std::int64_t>(first->add_beam_node(relative, second_node->node_type));
                                auto* const added_node = beam_node_at(first, added);
                                auto const count = beams->size();
                                for (std::uint64_t other_index = 0; other_index < count; ++other_index) {
                                    auto* const other = (*beams)[other_index].get();
                                    if (other == first || other == second) {
                                        continue;
                                    }
                                    redirect_beam_ends(other, second_node, added_node);
                                }
                            }
                        }
                        auto const split_index = static_cast<std::int64_t>(first->add_beam_node(split_fraction, BeamNodeType::standard_node));
                        auto* const split_node = beam_node_at(first, split_index);
                        for (auto* const affected : affected_beams) {
                            redirect_beam_ends(affected, merge_case->shared_node, split_node);
                        }
                        SupportFlag const previous_flags = first->flags;
                        auto const inherited = has_flag(previous_flags, SupportFlag::open_caps_for_lods) ? (second_flags & SupportFlag::open_caps_for_lods) : SupportFlag{};
                        auto const limit = rule->restricted ? (rule->value & limit_value_mask) : (rule->value | LIMIT_VALUE_UNRESTRICTED);
                        first->flags = (previous_flags & merged_flags_mask) | static_cast<SupportFlag>(limit) | inherited;
                        first->merge_deviation = tolerance;
                        second->set_owner_supports(nullptr);
                        beams->erase(beams->begin() + second_index);
                        first->end_positions(first_start, first_end, &frames, nullptr, nullptr);
                        ++completed_merges;
                        step.update(completed_merges, nullptr);
                        first_delta = first_end - first_start;
                        merged = true;
                    }
                }
            }
            if (!merged) {
                ++first_index;
            }
            merged_in_pass = merged_in_pass || merged;
        } while (first_index < beams->size());
        if (!merged_in_pass) {
            break;
        }
    }
}

SupportNode* Supports::corresponding_node(std::vector<std::unique_ptr<SupportBeam>> const& original, std::size_t current, SupportNode* node) {
    auto const* const beam_node = node->query_as_beam_node();
    if (beam_node == nullptr) {
        return node;
    }
    ASSERT(current != 0);
    std::size_t beam_position = 0;
    while (beam_node->owner_beam != original[beam_position].get()) {
        ++beam_position;
        ASSERT(current != beam_position);
    }
    auto* const owner = beam_node->owner_beam;
    auto const owner_node_count = owner->beam_nodes.size();
    ASSERT(static_cast<std::int32_t>(owner_node_count) >= 1);
    auto const limit = owner_node_count & 0xffffffff;
    std::size_t node_position = 0;
    while (true) {
        ASSERT(owner_node_count != node_position);
        if (owner->beam_nodes[node_position].get() == beam_node) {
            break;
        }
        ++node_position;
        ASSERT(limit != node_position);
    }
    auto const beam_count = beams.size();
    ASSERT_VECTOR_INDEX(beam_position, beam_count);
    auto* const mapped_beam = beams[beam_position].get();
    auto const mapped_node_count = mapped_beam->beam_nodes.size();
    ASSERT(static_cast<std::int32_t>(node_position) < static_cast<std::int32_t>(mapped_node_count));
    auto const mapped_position = node_position & 0xffffffff;
    ASSERT_VECTOR_INDEX(mapped_position, mapped_node_count);
    return mapped_beam->beam_nodes[mapped_position].get();
}

void Supports::restore_original_beams(engine::JobState* job_state, SupportsBuffer& buffer) {
    auto* const owner_coaster = coaster;
    auto saved_tracks_changes = false;
    if (owner_coaster != nullptr) {
        saved_tracks_changes = owner_coaster->tracks_changes != 0;
        owner_coaster->tracks_changes = false;
    }
    ASSERT(buffer.original_beams.empty());
    beams.swap(buffer.original_beams);
    auto const count = buffer.original_beams.size();
    beams.reserve(count);
    for (std::size_t position = 0; position != count; ++position) {
        auto* const source = buffer.original_beams[position].get();
        auto* const start = corresponding_node(buffer.original_beams, position, source->start_node);
        auto* const end = corresponding_node(buffer.original_beams, position, source->end_node);
        SupportFlag const source_flags = source->flags;
        auto beam = std::make_unique<SupportBeam>(this, start, end, source->type, &source->size, &source_flags,
                                                    static_cast<std::uint32_t>(source->color_index), source->roll);
        if (source->second_pick_object != nullptr && beam->second_pick_object != source->second_pick_object) {
            beam->second_pick_object = source->second_pick_object;
        }
        beam->offset = source->offset;
        beam->start_height_offset = source->start_height_offset;
        beam->end_height_offset = source->end_height_offset;
        beam->start_extension = source->start_extension;
        beam->end_extension = source->end_extension;
        beam->accumulated_length = source->accumulated_length;
        beam->merge_deviation = 0;
        beam->cache_index = source->cache_index;
        auto const node_count = source->beam_nodes.size();
        if (static_cast<std::int32_t>(node_count) >= 1) {
            for (std::size_t node_position = 0; node_position != (node_count & 0xffffffff); ++node_position) {
                auto const current_count = source->beam_nodes.size();
                ASSERT_VECTOR_INDEX(node_position, current_count);
                auto const* const source_node = source->beam_nodes[node_position].get();
                beam->add_beam_node(source_node->relative_position, source_node->node_type);
            }
        }
        beams.emplace_back(std::move(beam));
    }
    if (!beams.empty()) {
        update_restored_beams(job_state, &beams);
    }
    if (coaster != nullptr) {
        coaster->tracks_changes = saved_tracks_changes;
    }
}

void Supports::add_dependent_supports(std::vector<Support*>& supports) {
    for (;;) {
        if (beams.empty()) {
            break;
        }
        auto changed = false;
        for (auto const& beam_pointer : beams) {
            Support* const beam = beam_pointer.get();
            if (std::find(supports.data(), supports.data() + supports.size(), beam) != supports.data() + supports.size()) {
                continue;
            }
            if (beam->find_dependency(supports.data(), supports.data() + supports.size()) == supports.data() + supports.size()) {
                continue;
            }
            supports.push_back(beam);
            changed = true;
        }
        for (auto const& beam : beams) {
            auto const node_count = static_cast<std::int32_t>(beam->beam_nodes.size());
            if (node_count < 1) {
                continue;
            }
            for (std::uint64_t node_index = 0; node_index != static_cast<std::uint32_t>(node_count); ++node_index) {
                ASSERT_VECTOR_INDEX(node_index, beam->beam_nodes.size());
                Support* const node = beam->beam_nodes[node_index].get();
                if (std::find(supports.data(), supports.data() + supports.size(), node) != supports.data() + supports.size()) {
                    continue;
                }
                if (node->find_dependency(supports.data(), supports.data() + supports.size()) == supports.data() + supports.size()) {
                    continue;
                }
                supports.push_back(node);
                changed = true;
            }
        }
        if (!changed) {
            break;
        }
    }
    order_by_dependency(supports);
}

void Supports::order_by_dependency(std::vector<Support*>& supports) {
    std::vector<Support*> nodes_without_beams;
    std::vector<Support*> beams_without_nodes;
    for (auto remaining = supports.size(); remaining != 0; --remaining) {
        auto* const support = supports[remaining - 1];
        auto const* const node = support->query_as_node();
        if (node != nullptr) {
            if (node->query_as_free_node() == nullptr && node->query_as_footer_node() == nullptr) {
                continue;
            }
            nodes_without_beams.push_back(support);
            supports.erase(supports.begin() + static_cast<std::ptrdiff_t>(remaining - 1));
            continue;
        }
        auto const* const beam = support->query_as_beam();
        if (beam == nullptr || static_cast<std::uint32_t>(beam->beam_nodes.size()) != 0) {
            continue;
        }
        beams_without_nodes.push_back(support);
        supports.erase(supports.begin() + static_cast<std::ptrdiff_t>(remaining - 1));
    }
    if (supports.size() > 1) {
        auto const count = supports.size();
        auto const last_position = count - 1;
        for (std::size_t position = 0; position != last_position; ++position) {
            for (std::size_t moved = 0;; ++moved) {
                auto* const first = supports.data();
                auto* const last = first + supports.size();
                auto* const support = first[position];
                if (support->find_dependency(first + position + 1, last) == last) {
                    break;
                }
                supports.erase(supports.begin() + static_cast<std::ptrdiff_t>(position));
                supports.push_back(support);
                if (moved + 1 == count - position) {
                    engine::Tools::intern_error("Circular support references detected (A)");
                }
            }
        }
        for (std::size_t position = 0; position != last_position; ++position) {
            auto* const first = supports.data();
            auto* const last = first + supports.size();
            if (first[position]->find_dependency(first + position + 1, last) != last) {
                engine::Tools::intern_error("Circular support references detected (B)");
            }
        }
    }
    supports.insert(supports.begin(), nodes_without_beams.begin(), nodes_without_beams.end());
    supports.insert(supports.end(), beams_without_nodes.begin(), beams_without_nodes.end());
}

void Supports::remove_footer_node_at(std::int32_t index) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, footer_nodes.size());
    auto const node = std::move(footer_nodes[position]);
    node->owner_supports = nullptr;
    footer_nodes.erase(footer_nodes.begin() + position);
    if (coaster != nullptr) {
        std::uint32_t const changes = NODES_CHANGED_CHANGES;
        coaster->add_changes(changes);
    }
}

void Supports::remove_free_node_at(std::int32_t index) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, free_nodes.size());
    auto const node = std::move(free_nodes[position]);
    node->owner_supports = nullptr;
    free_nodes.erase(free_nodes.begin() + position);
    if (coaster != nullptr) {
        std::uint32_t const changes = NODES_CHANGED_CHANGES;
        coaster->add_changes(changes);
    }
}

engine::RefObject* Supports::generated_rail_connector_object(std::int32_t index) const {
    if (index < 0) {
        return nullptr;
    }
    auto const count = static_cast<std::int32_t>(generated_objects.size());
    if (count <= index) {
        return nullptr;
    }
    auto const& entry = generated_objects[static_cast<std::uint32_t>(index)];
    if (entry.type != SupportTemplateType::rail_connector) {
        return nullptr;
    }
    return entry.object.get();
}

void Supports::iterate_nodes(SupportNodeIterator& iterator, bool user_nodes, bool generated_nodes) {
    if (user_nodes) {
        for (auto const& node : free_nodes) {
            iterator.visit(node.get());
        }
        for (auto const& node : footer_nodes) {
            iterator.visit(node.get());
        }
        for (auto const& pick : pick_objects) {
            iterator.visit_pick_object_nodes(pick.get());
        }
        if (coaster != nullptr) {
            iterator.visit_track_nodes(coaster);
        }
    }
    if (!generated_nodes) {
        return;
    }
    for (auto const& node : generated_free_nodes) {
        iterator.visit(node.get());
    }
    for (auto const& node : generated_footer_nodes) {
        iterator.visit(node.get());
    }
    for (auto const& connector : attachments) {
        iterator.visit_rail_nodes(connector.get());
    }
    for (auto const& beam : generated_beams) {
        auto const count = beam->beam_nodes.size();
        if (count == 0) {
            continue;
        }
        auto const* const nodes = beam->beam_nodes.data();
        for (std::size_t index = 0; index != count; ++index) {
            iterator.visit(static_cast<SupportNode*>(nodes[index].get()));
        }
    }
}

bool Supports::refresh_wood_magic(Terrain* terrain) {
    if (terrain == nullptr) {
        return false;
    }
    auto* const owner = coaster;
    if (owner == nullptr) {
        return false;
    }
    auto const build_mode = options.build_mode;
    if (build_mode == WoodenSupportBuildMode::disabled) {
        wood_magic.reset();
        return false;
    }
    if (wood_magic == nullptr) {
        static std::weak_ptr<WoodMagicImplementation> implementation;
        wood_magic = implementation.lock();
        if (wood_magic == nullptr) {
            wood_magic = std::make_shared<WoodMagicImplementation>();
            implementation = wood_magic;
        }
    }
    wood_magic->refresh(build_mode, options.build_style, owner, terrain);
    return false;
}

OwnedFreeNode Supports::take_free_node(std::int32_t index) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    auto const count = free_nodes.size();
    ASSERT_VECTOR_INDEX(position, count);
    auto node = std::move(free_nodes[position]);
    node->owner_supports = nullptr;
    free_nodes.erase(free_nodes.begin() + position);
    add_coaster_supports_changes();
    return node;
}

OwnedFooterNode Supports::take_footer_node(std::int32_t index) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    auto const count = footer_nodes.size();
    ASSERT_VECTOR_INDEX(position, count);
    auto node = std::move(footer_nodes[position]);
    node->owner_supports = nullptr;
    footer_nodes.erase(footer_nodes.begin() + position);
    add_coaster_supports_changes();
    return node;
}

void Supports::delete_beam_at(std::int32_t index) {
    remove_beam_at(index);
}

void Supports::exchange_beams(std::vector<std::unique_ptr<SupportBeam>>& other) {
    detach_and_clear(beams);
    beams.swap(other);
}

void Supports::add_coaster_supports_changes() {
    if (coaster == nullptr) {
        return;
    }
    coaster->add_supports_changes();
}

std::int32_t Supports::generated_object_index(void const* object) const {
    if (object == nullptr) {
        return -1;
    }
    if (generated_objects.empty()) {
        return -1;
    }
    auto const count = generated_objects.size();
    for (std::size_t index = 0; index != count; ++index) {
        if (generated_objects[index].object.get() == object) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

void Supports::insert_owned_free_node(std::int32_t index, OwnedFreeNode& node) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT(position <= free_nodes.size());
    auto* const inserted = free_nodes.insert(free_nodes.begin() + position, std::move(node))->get();
    inserted->owner_supports = this;
    inserted->clear_prefab_index();
    add_coaster_supports_changes();
}

void Supports::insert_owned_footer_node(std::int32_t index, OwnedFooterNode& node) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT(position <= footer_nodes.size());
    auto* const inserted = footer_nodes.insert(footer_nodes.begin() + position, std::move(node))->get();
    inserted->owner_supports = this;
    inserted->clear_prefab_index();
    add_coaster_supports_changes();
}

void Supports::insert_owned_beam(std::int32_t index, OwnedSupportBeam& beam) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT(position <= beams.size());
    auto* const inserted = beams.insert(beams.begin() + position, std::move(beam))->get();
    inserted->set_owner_supports(this);
    inserted->clear_prefab_index();
    add_coaster_supports_changes();
}

namespace {
constexpr std::int32_t rail_connector_kind = 1;

constexpr std::uint32_t CONNECTOR_PROPERTIES_SHIFT = 4;

constexpr std::uint32_t connector_properties_mask = 0xff;

constexpr std::uint32_t CONNECTOR_PROPERTIES_LIMIT = 6;
}

std::size_t Supports::add_generated_object(SupportTemplateType type, engine::RefObject* object) {
    auto const index = generated_objects.size();
    generated_objects.push_back({.object = engine::IntrusivePointer<engine::RefObject>::retained(object), .type = type});
    return index;
}

bool Supports::rebuild_prefab_parts(engine::JobState& job_state, Terrain* terrain) {
    for (auto position = generated_beams.rbegin(); position != generated_beams.rend(); ++position) {
        auto& beam = *position;
        auto* const owner = beam->owner_supports;
        if (owner != nullptr && beam->pick_object != nullptr) {
            erase_pick_object(owner->pick_objects, beam->pick_object.get());
        }
        beam->owner_supports = nullptr;
        beam.reset();
    }
    generated_beams.clear();
    for (auto& footer : generated_footer_nodes) {
        footer->owner_supports = nullptr;
        footer.reset();
    }
    auto changed = !generated_footer_nodes.empty();
    generated_footer_nodes.clear();
    if (!attachments.empty()) {
        for (auto& attachment : attachments) {
            attachment.reset();
        }
        attachments.clear();
        changed = true;
    }
    if (!generated_free_nodes.empty()) {
        for (auto& node : generated_free_nodes) {
            node->owner_supports = nullptr;
            node.reset();
        }
        generated_free_nodes.clear();
        changed = true;
    }
    if (!generated_objects.empty()) {
        generated_objects.clear();
        changed = true;
    }
    auto* const owner_coaster = coaster;
    if (owner_coaster == nullptr) {
        return changed;
    }
    auto* const park = owner_coaster->park;
    if (park == nullptr) {
        return changed;
    }
    auto const track_count = static_cast<std::uint32_t>(owner_coaster->custom_tracks.size());
    if (static_cast<std::int32_t>(track_count) < 1) {
        return changed;
    }
    for (std::uint64_t track_index = 0; track_index != track_count; ++track_index) {
        auto const& tracks = owner_coaster->custom_tracks;
        ASSERT_VECTOR_INDEX(track_index, tracks.size());
        auto* const track = tracks[track_index].get();
        auto const point_count = track->support_track_point_count();
        if (point_count < 1) {
            continue;
        }
        for (std::int32_t point_index = 0; point_index != point_count; ++point_index) {
            auto* const point = track->support_track_point(point_index);
            auto* const connector = point->rail_connector.get();
            if (connector->kind != rail_connector_kind) {
                continue;
            }
            auto& path = connector->path();
            if (path.text.empty()) {
                continue;
            }
            auto const coord = track->step_coord_from_vertex_span_position(point->vertex_span_position);
            auto* const prefab = park->support_template_or_prefab(job_state, path);
            if (prefab == nullptr) {
                auto const distance = track->trace_distance(TrackTrace::heartline, coord);
                auto const converted = current_length_to_unit(distance);
                auto const* const unit_name = current_length_unit_name();
                engine::add_job_warning_formatted(job_state, "Prefab at %f%s on main spline failed to load", converted, unit_name);
                continue;
            }
            engine::Matrix4x3rm<double> frame;
            track->matrix_at(TrackTrace::center, coord, true, frame);
            changed = true;
            auto const flags = static_cast<std::uint32_t>(connector->flags);
            auto const properties = (flags >> CONNECTOR_PROPERTIES_SHIFT) & connector_properties_mask;
            auto const placement_value = properties < CONNECTOR_PROPERTIES_LIMIT ? flags >> CONNECTOR_PROPERTIES_SHIFT : 1;
            place_rail_connector_prefab(prefab, &frame, track, &coord.value, terrain, static_cast<std::uint8_t>(placement_value),
                                        static_cast<std::uint32_t>(connector->color_index), point,
                                        has_flag(connector->flags, SupportFlag::dims_tunnel));
        }
    }
    return changed;
}
}
