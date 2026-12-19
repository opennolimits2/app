#include "nolimits/path_geometry.hpp"

#include "engine/exact_vector3_order.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/supports.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
constexpr auto free_node_flags = static_cast<SupportFlag>(0x40000000);
constexpr auto own_beam_flags = static_cast<SupportFlag>(0x40000000);
constexpr auto beam_visited_flag = static_cast<SupportFlag>(0x80000);
constexpr auto other_beam_flags = own_beam_flags | beam_visited_flag;
constexpr std::size_t MAXIMUM_INDEX_COUNT = 0x7ffffffe;

}

namespace {

void append_curb_segments(std::vector<PathCurbSegment>& segments, PathEntry const& other, std::uint32_t entry_number) {
    auto const previous_count = segments.size();
    segments.insert(segments.end(), other.curb_segments.begin(), other.curb_segments.end());
    for (auto index = previous_count; index < segments.size(); ++index) {
        segments[index].path_index = static_cast<std::int32_t>(entry_number);
    }
}

}

void Supports::mark_shared_beam_ends() const {
    auto const size = beams.size();
    auto const count = static_cast<std::int32_t>(size);
    if (count < 1) {
        return;
    }
    for (std::size_t first_index = 0; first_index != static_cast<std::uint32_t>(count); ++first_index) {
        auto* const beam = beam_at(first_index, size);
        auto flags = beam->flags;
        if (has_flag(flags, beam_visited_flag)) {
            return;
        }
        auto start_shared = false;
        auto end_shared = false;
        auto const start_node = beam->start_node;
        auto const end_node = beam->end_node;
        for (std::size_t other_index = 0; other_index != static_cast<std::uint32_t>(count); ++other_index) {
            if (other_index == first_index) {
                continue;
            }
            auto* const other = beam_at(other_index, size);
            if (has_flag(other->flags, beam_visited_flag)) {
                break;
            }
            if (other->type != beam->type || other->second_pick_object != beam->second_pick_object) {
                continue;
            }
            auto const start_unshared = start_node != other->start_node && start_node != other->end_node;
            if (!start_unshared && end_shared) {
                start_shared = true;
                break;
            }
            start_shared = !start_unshared || start_shared;
            auto const end_unshared = end_node != other->start_node && end_node != other->end_node;
            end_shared = !end_unshared || end_shared;
            if (end_unshared || !start_shared) {
                continue;
            }
            break;
        }
        if (start_shared) {
            flags |= SupportFlag::open_start_cap;
            beam->flags = flags;
        }
        if (end_shared) {
            flags |= SupportFlag::open_end_cap;
            beam->flags = flags;
        }
    }
}

void PathEntry::rebuild_geometry(engine::JobState* job, std::int32_t index, PathTable* table, Paths* manager, Paths* same_manager) {
    for (auto const& object : owned_objects) {
        static_cast<engine::GameObject*>(object.get())->remove_from_octree();
    }
    owned_objects.clear();
    if (curb_segments.empty()) {
        return;
    }
    std::vector<PathCurbSegment> segments = curb_segments;
    auto entry_number = std::uint32_t{0};
    for (auto* other = manager->entries.data(), * const end = other + manager->entries.size(); other != end; ++other, ++entry_number) {
        if (other == this) {
            continue;
        }
        if (!bounds.overlaps(other->bounds)) {
            continue;
        }
        append_curb_segments(segments, *other, entry_number);
    }
    merge_curb_segment_ends(&segments, index);
    bridge_curb_segment_gaps(&segments, index);
    Supports supports;
    supports.joint_angle_limit = engine::radians(140.0);
    engine::Vector3Indices indices(MAXIMUM_INDEX_COUNT);
    auto const base_flags = support_flags_from_properties(0);
    auto& curb_materials = same_manager->curb_materials;
    auto const free_flags = free_node_flags;
    for (auto* segment = segments.data(), * const end = segment + segments.size(); segment != end; ++segment) {
        auto const material_index = segment->curb_material_index;
        if (!(curb_materials.size() > material_index) || curb_materials.data() == nullptr) {
            continue;
        }
        auto& material = curb_materials[material_index];
        auto const lowered = material.height * -0.5f;
        auto const offset = material.height_above_path + lowered;
        FreeNode const start_point{.position = {.x = 0.0f + segment->start.x, .y = offset + segment->start.y, .z = segment->start.z + 0.0f}};
        FreeNode const end_point{.position = {.x = 0.0f + segment->end.x, .y = offset + segment->end.y, .z = segment->end.z + 0.0f}};
        auto const start_index = static_cast<std::int64_t>(indices.index_or_add(start_point.position));
        auto const end_index = static_cast<std::int64_t>(indices.index_or_add(end_point.position));
        SupportFreeNode* start_node = nullptr;
        SupportFreeNode* end_node = nullptr;
        auto const known_count = static_cast<std::int32_t>(supports.free_nodes.size());
        if (start_index == known_count) {
            start_node = supports.add_free_support_node(start_point.position, &free_flags);
            if (end_index == static_cast<std::int32_t>(supports.free_nodes.size())) {
                end_node = supports.add_free_support_node(end_point.position, &free_flags);
            } else {
                end_node = supports.free_node_at(end_index);
            }
        } else {
            start_node = supports.free_node_at(start_index);
            if (end_index == known_count) {
                end_node = supports.add_free_support_node(end_point.position, &free_flags);
            } else {
                end_node = supports.free_node_at(end_index);
            }
        }
        if (start_node == end_node) {
            continue;
        }
        auto beam_type = BeamType::none;
        auto const resource = material.prepare_curb_resources(job, &beam_type);
        auto const beam_flags = (segment->path_index == index ? own_beam_flags : other_beam_flags) | base_flags;
        auto* const beam = supports.add_beam(start_node, end_node, static_cast<std::int32_t>(beam_type), &beam_flags, material.width, material.height, 0.0f, material.color);
        if (beam == nullptr) {
            continue;
        }
        beam->accumulated_length = segment->accumulated_length;
        if (resource == nullptr) {
            continue;
        }
        if (beam->second_pick_object.get() != resource.get()) {
            beam->second_pick_object = engine::IntrusivePointer<engine::RefObject>::retained(resource.get());
        }
    }
    if (supports.beams.size() < 1) {
        return;
    }
    supports.mark_shared_beam_ends();
    for (auto const& object : owned_objects) {
        static_cast<engine::GameObject*>(object.get())->remove_from_octree();
    }
    owned_objects.clear();
    CoasterStyleSettings style_settings;
    style_settings.support_color = 0xffffffff;
    supports.build(owned_objects, job, table, &style_settings, nullptr);
}
}
