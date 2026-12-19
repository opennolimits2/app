#include "engine/prog_mesh_object.hpp"

#include "engine/allege.hpp"
#include "engine/chunked_file.hpp"
#include "engine/error_object.hpp"
#include "engine/face_list.hpp"
#include "engine/index_buffer.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/moving_object.hpp"
#include "engine/node.hpp"
#include "engine/node_owner.hpp"
#include "engine/prog_mesh_check_scene_callback.hpp"
#include "engine/prog_mesh_collapse.hpp"
#include "engine/prog_mesh_collapse_chunk.hpp"
#include "engine/prog_mesh_creation_node_object.hpp"
#include "engine/prog_mesh_discrete_settings_chunk.hpp"
#include "engine/prog_mesh_dist_settings_chunk.hpp"
#include "engine/prog_mesh_file.hpp"
#include "engine/prog_mesh_index_buffer.hpp"
#include "engine/prog_mesh_index_list.hpp"
#include "engine/prog_mesh_instance.hpp"
#include "engine/prog_mesh_sub_object_chunk.hpp"
#include "engine/prog_meshes_chunk.hpp"
#include "engine/render_object.hpp"
#include "engine/render_object_buffer_node.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_context_acquisition.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shader.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/vertex_buffer_writer.hpp"
#include "engine/vertex_conversion_scratch.hpp"
#include "engine/vertex_input_layout.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

namespace engine {

ProgMeshObject::ProgMeshObject(ShaderFlag const* shader_flags, GameObjectFlag const* construction_flags)
    : MovingObject(construction_flags, nullptr, nullptr) {
    index_counts = {};
    distance_levels = {};
    creation_shader_flags = *shader_flags;
    discrete_levels = true;
    level_of_detail_frame = -1;
}

namespace {

struct ProgMeshDistanceLevelLess {
    bool operator()(ProgMeshDistanceLevel const& first, ProgMeshDistanceLevel const& second) const {
        return first.distance < second.distance;
    }
};

struct IndexRange {
    std::uint16_t high = 0;
    std::uint16_t low = 0;
};

IndexRange index_range(std::vector<std::uint16_t> const& indices) {
    if (indices.empty()) {
        return {};
    }
    IndexRange range{.high = indices[0], .low = indices[0]};
    for (std::size_t position = 1; position != indices.size(); ++position) {
        auto const value = indices[position];
        if (value > range.high) {
            range.high = value;
        } else if (value < range.low) {
            range.low = value;
        }
    }
    return range;
}

}

std::int32_t ProgMeshObject::packed_pair(std::uint16_t low, std::uint16_t high) {
    return static_cast<std::int32_t>((static_cast<std::uint32_t>(high) << 16) | low);
}

ProgMeshObject::~ProgMeshObject() {
    set_model(nullptr);
    groups.clear();
    collapses.clear();
    sub_objects.clear();
    release_render_object_buffer_nodes(buffer_nodes);
    for (auto& lists : index_lists) {
        lists.clear();
    }
    for (auto position = render_lists.size(); position != 0; --position) {
        render_lists[position - 1].clear();
    }
}

void ProgMeshObject::reset_distance_levels() {
    distance_level_count = 0;
    distance_levels = {};
}

void ProgMeshObject::set_discrete_levels(bool discrete) {
    discrete_levels = discrete;
}

std::int32_t ProgMeshObject::find_sub_object(ProgMeshSubObject* sub_object, std::int32_t* group_index) const {
    auto const group_count = groups.size();
    auto const low_group_count = static_cast<std::uint32_t>(group_count);
    auto const signed_group_count = static_cast<std::int64_t>(static_cast<std::int32_t>(group_count));
    if (static_cast<std::int32_t>(group_count) >= 1) {
        auto within_signed_count = true;
        for (std::uint64_t group_position = 0;;) {
            auto const& list = groups[group_position]->sub_objects;
            auto const list_count = list.size();
            if (static_cast<std::int32_t>(list_count) >= 1) {
                for (std::uint64_t list_position = 0; list_position != static_cast<std::uint32_t>(list_count); ++list_position) {
                    if (list[list_position] != sub_object) {
                        continue;
                    }
                    *group_index = static_cast<std::int32_t>(group_position);
                    if (within_signed_count) {
                        return static_cast<std::int32_t>(list_position);
                    }
                    *group_index = -1;
                    ASSERT(false);
                }
            }
            ++group_position;
            within_signed_count = static_cast<std::int64_t>(group_position) < signed_group_count;
            if (group_position == low_group_count) {
                break;
            }
        }
    }
    *group_index = -1;
    ASSERT(false);
}

std::int32_t ProgMeshObject::index_of_sub_object(ProgMeshSubObject* sub_object) const {
    auto const found = std::ranges::find(sub_objects, sub_object, &std::unique_ptr<ProgMeshSubObject>::get);
    if (found == sub_objects.end()) {
        return -1;
    }
    auto const offset = static_cast<std::size_t>(found - sub_objects.begin());
    ASSERT(offset < INT32_MAX - 1);
    return static_cast<std::int32_t>(offset);
}

void ProgMeshObject::build_collapse_table(std::vector<std::int32_t>& table) const {
    std::vector<std::vector<std::uint16_t>> scratch;
    auto const& lists = index_lists[0];
    if (lists.size() != 0) {
        scratch.resize(lists.size());
        for (std::size_t position = 0; position != lists.size(); ++position) {
            auto const& list = *lists[position];
            auto const count = static_cast<std::uint32_t>(list.index_count);
            scratch[position].resize(count);
            for (std::uint32_t index = 0; index != count; ++index) {
                scratch[position][index] = list.indices[index];
            }
        }
    }
    auto const collapse_count = static_cast<std::int32_t>(collapses.size());
    auto const required = static_cast<std::size_t>(static_cast<std::int64_t>(collapse_count));
    table.resize(required);
    if (collapse_count < 1) {
        return;
    }
    auto const sub_object_count = static_cast<std::int32_t>(sub_objects.size());
    for (std::size_t collapse_position = 0; collapse_position != static_cast<std::uint32_t>(collapse_count); ++collapse_position) {
        auto const size = table.size();
        ASSERT(size < std::size_t(INT32_MAX - 1));
        auto const& collapse = *collapses[collapse_position];
        table[collapse_position] = static_cast<std::int32_t>(size);
        if (sub_object_count >= 1) {
            for (std::size_t sub_position = 0; sub_position != static_cast<std::uint32_t>(sub_object_count); ++sub_position) {
                auto const sub_index = static_cast<std::int32_t>(sub_position);
                auto found = false;
                for (auto const& change : collapse.vertex_changes) {
                    if (index_of_sub_object(change.sub_object) == sub_index) {
                        found = true;
                        break;
                    }
                }
                std::uint32_t removed = 0;
                for (auto const& removal : collapse.face_removals) {
                    if (index_of_sub_object(removal.sub_object) == sub_index) {
                        found = true;
                        ++removed;
                    }
                }
                if (!found) {
                    continue;
                }
                auto& indices = scratch[sub_position];
                auto const before = index_range(indices);
                table.push_back(sub_index);
                for (auto const& change : collapse.vertex_changes) {
                    if (index_of_sub_object(change.sub_object) != sub_index) {
                        continue;
                    }
                    auto const corner_position = static_cast<std::int32_t>(static_cast<std::uint32_t>(change.face) * 3 + static_cast<std::uint32_t>(change.corner));
                    table.push_back(corner_position);
                    auto const previous = scratch[sub_position][corner_position];
                    table.push_back(packed_pair(previous, change.collapsed_vertex));
                    scratch[sub_position][corner_position] = change.collapsed_vertex;
                }
                table.push_back(-1);
                auto const removed_indices = removed * 3;
                table.push_back(static_cast<std::int32_t>(removed_indices));
                indices.resize(indices.size() - removed_indices);
                auto const after = index_range(indices);
                table.push_back(packed_pair(before.low, before.high));
                table.push_back(packed_pair(after.low, after.high));
            }
        }
        table.push_back(-1);
    }
}

IntrusivePointer<RefObject> ProgMeshObject::create_node_object() {
    ASSERT(loaded);
    if (discrete_levels) {
        if (discrete_render_list_count == 0) {
            auto const saved_level = level;
            if (distance_level_count == 0) {
                set_level(0);
                build_index_buffers(render_lists[0]);
                render_list_distances[0] = 0;
                discrete_render_list_count = discrete_render_list_count + 1;
            } else {
                std::int32_t previous_level = -1;
                if (distance_levels[0].level >= 1) {
                    set_level(0);
                    build_index_buffers(render_lists[discrete_render_list_count]);
                    render_list_distances[discrete_render_list_count] = 0;
                    discrete_render_list_count = discrete_render_list_count + 1;
                    previous_level = 0;
                }
                for (std::int32_t position = 0; position < distance_level_count; ++position) {
                    if (distance_levels[position].level == previous_level) {
                        continue;
                    }
                    set_level(distance_levels[position].level);
                    build_index_buffers(render_lists[discrete_render_list_count]);
                    render_list_distances[discrete_render_list_count] = distance_levels[position].distance;
                    discrete_render_list_count = discrete_render_list_count + 1;
                    previous_level = distance_levels[position].level;
                }
            }
            set_level(saved_level);
        }
    } else {
        if (index_lists[0].empty()) {
            for (std::size_t position = 0; position != index_lists.size(); ++position) {
                build_index_lists(index_lists[position], &index_counts[position]);
            }
        }
        if (collapse_table.empty()) {
            build_collapse_table(collapse_table);
        }
    }
    auto const construction_flags = flags;
    IntrusivePointer<RefObject> result(new ProgMeshInstance(this, model.get(), &construction_flags));
    return result;
}

void ProgMeshObject::build_index_lists(std::vector<std::unique_ptr<ProgMeshIndexList>>& lists, std::int32_t* index_count) {
    auto const sub_object_count = sub_objects.size();
    lists.reserve(std::max(lists.size(), sub_object_count));
    for (std::size_t position = 0; position != sub_object_count; ++position) {
        auto const& sub_object = *sub_objects[position];
        auto const& layout = *sub_object.source->entry;
        lists.push_back(std::make_unique<ProgMeshIndexList>(layout.shader, layout.vertex_buffer, sub_object));
    }
    *index_count = 0;
}

bool ProgMeshObject::load(JobState* job_state, File* file, ProgMeshCheckSceneCallback* callback) {
    ProgMeshFile chunk(job_state, this, callback);
    auto error = ChunkedFile::load(&chunk, file);
    if (error != nullptr) {
        job_state->add_load_error(error);
        return false;
    }
    auto* const loaded_model = model.get();
    if (loaded_model != nullptr) {
        for (auto const& mesh : loaded_model->meshes) {
            mesh->invalidate(MeshInvalidationFlag::geometry | MeshInvalidationFlag::faces | MeshInvalidationFlag::materials);
            mesh->bounds(*job_state, loaded_model->source_path);
        }
    }
    loaded = true;
    return true;
}

std::int32_t ProgMeshObject::level_for_relative_collapse(double relative_collapse) const {
    auto const total = static_cast<std::int32_t>(collapses.size());
    auto const scaled = static_cast<double>(total) * relative_collapse;
    auto const bias = !(scaled >= 0.0) ? -0x1.ffffffffffffcp-2 : 0.5;
    auto const converted = saturating_truncation(scaled + bias);
    auto const limited = converted < total ? converted : total;
    return converted > 0 ? limited : 0;
}

bool ProgMeshObject::write(JobState* job_state, File* file) {
    auto const saved_level = level;
    set_level(0);
    ProgMeshFile chunk(job_state, this, nullptr);
    auto error = ChunkedFile::save(&chunk, file);
    auto const succeeded = error == nullptr;
    error.reset();
    set_level(saved_level);
    return succeeded;
}

void ProgMeshObject::reorder_faces() {
    JobState job_state;
    auto const saved_level = level;
    set_level(0);
    std::vector<std::int32_t> remap;
    std::vector<ProgMeshFace> scratch;
    for (auto const& group : groups) {
        for (auto* const sub_object : group->sub_objects) {
            auto const face_count = static_cast<std::int32_t>(sub_object->faces.size());
            remap.resize(static_cast<std::size_t>(static_cast<std::int64_t>(face_count)));
            if (face_count >= 1) {
                std::memset(remap.data(), 0xff, static_cast<std::size_t>(face_count) * sizeof(std::int32_t));
            }
            auto counter = face_count;
            for (auto const& collapse : collapses) {
                for (auto& removal : collapse->face_removals) {
                    if (removal.sub_object != sub_object) {
                        continue;
                    }
                    --counter;
                    remap[static_cast<std::size_t>(removal.face)] = counter;
                    removal.face = counter;
                }
            }
            for (auto index = remap.size(); index != 0; --index) {
                if (remap[index - 1] != -1) {
                    continue;
                }
                --counter;
                remap[index - 1] = counter;
            }
            for (auto const& collapse : collapses) {
                for (auto& change : collapse->vertex_changes) {
                    if (change.sub_object != sub_object) {
                        continue;
                    }
                    change.face = remap[static_cast<std::size_t>(change.face)];
                }
            }
            if (sub_object->faces.empty()) {
                continue;
            }
            auto const count = sub_object->faces.size();
            scratch.resize(count);
            for (std::size_t index = 0; index != count; ++index) {
                scratch[static_cast<std::size_t>(remap[index])] = sub_object->faces[index];
            }
            for (std::size_t index = 0; index != count; ++index) {
                sub_object->faces[index] = scratch[index];
            }
            scratch.clear();
        }
    }
    set_level(saved_level);
    auto* const loaded_model = model.get();
    if (loaded_model != nullptr) {
        for (auto const& mesh : loaded_model->meshes) {
            mesh->invalidate(MeshInvalidationFlag::geometry | MeshInvalidationFlag::faces | MeshInvalidationFlag::materials);
            mesh->bounds(job_state, loaded_model->source_path);
        }
    }
    loaded = true;
}

void ProgMeshObject::set_level(std::int32_t target) {
    auto current = static_cast<std::int64_t>(level);
    if (current < target) {
        for (; current != target; ++current) {
            auto* const collapse = collapses[current].get();
            for (auto const& removal : collapse->face_removals) {
                removal.sub_object->faces[removal.face].removed = true;
            }
            for (auto& change : collapse->vertex_changes) {
                auto& vertex = change.sub_object->faces[change.face].vertices.data()[change.corner];
                change.previous_vertex = vertex;
                vertex = change.collapsed_vertex;
            }
        }
        level = target;
        return;
    }
    if (current <= target) {
        return;
    }
    for (; current > target; --current) {
        auto const* collapse = collapses[current - 1].get();
        for (auto const& removal : collapse->face_removals) {
            removal.sub_object->faces[removal.face].removed = false;
        }
        for (auto const& change : collapse->vertex_changes) {
            change.sub_object->faces[change.face].vertices.data()[change.corner] = change.previous_vertex;
        }
    }
    level = target;
}

void ProgMeshObject::add_distance_level(std::int32_t new_level, float distance) {
    auto const count = distance_level_count;
    if (count > 4) {
        return;
    }
    auto const next_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(count) + 1);
    distance_levels[static_cast<std::size_t>(count)].level = new_level;
    distance_levels[static_cast<std::size_t>(count)].distance = distance;
    distance_level_count = next_count;
    std::sort(distance_levels.begin(), distance_levels.begin() + next_count, ProgMeshDistanceLevelLess{});
    auto const sorted_count = distance_level_count;
    if (sorted_count < 1) {
        return;
    }
    auto const first_distance = distance_levels[0].distance;
    auto first_rate = 0.0f;
    if (first_distance > 2.384185791015625e-7f) {
        first_rate = static_cast<float>(distance_levels[0].level) / first_distance;
    }
    distance_levels[0].levels_per_distance = first_rate;
    auto previous_distance = first_distance;
    for (std::int64_t index = 1; index != sorted_count; ++index) {
        auto const entry_distance = distance_levels[static_cast<std::size_t>(index)].distance;
        auto const span = entry_distance - previous_distance;
        auto rate = 0.0f;
        if (span > 2.384185791015625e-7f) {
            auto const difference = static_cast<std::int32_t>(static_cast<std::uint32_t>(distance_levels[static_cast<std::size_t>(index)].level) -
                                                              static_cast<std::uint32_t>(distance_levels[static_cast<std::size_t>(index - 1)].level));
            rate = static_cast<float>(difference) / span;
        }
        distance_levels[static_cast<std::size_t>(index)].levels_per_distance = rate;
        previous_distance = entry_distance;
    }
}

std::int32_t ProgMeshObject::level_at(ViewState const& view, Vector3<float> const& position) const {
    auto const count = distance_level_count;
    if (count < 1) {
        return 0;
    }
    auto const offset_x = view.level_of_detail_position.x - position.x;
    auto const offset_y = view.level_of_detail_position.y - position.y;
    auto const offset_z = view.level_of_detail_position.z - position.z;
    auto const squared_distance = offset_x * offset_x + offset_y * offset_y + offset_z * offset_z;
    auto const distance = squared_distance * view.level_of_detail_distance_scale + view.level_of_detail_distance_bias;
    auto previous_distance = 0.0f;
    std::int32_t previous_level = 0;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const& entry = distance_levels[static_cast<std::size_t>(index)];
        if (entry.distance == distance) {
            return entry.level;
        }
        if (entry.distance > distance) {
            if (discrete_levels) {
                return previous_level;
            }
            auto const interpolated =
                static_cast<std::int32_t>((distance - previous_distance) * entry.levels_per_distance + static_cast<float>(previous_level));
            auto const limited = interpolated < entry.level ? interpolated : entry.level;
            return previous_level < interpolated ? limited : previous_level;
        }
        previous_level = entry.level;
        previous_distance = entry.distance;
    }
    return previous_level;
}

void ProgMeshObject::update_level_of_detail(ViewState const& view) {
    if (!level_of_detail_enabled) {
        return;
    }
    auto const frame = render_view_counter();
    if (frame == level_of_detail_frame) {
        return;
    }
    level_of_detail_frame = frame;
    set_level(level_at(view, bounding_box.center));
}

void ProgMeshCollapse::add_face_removal(ProgMeshSubObject* sub_object, std::int32_t face) {
    face_removals.push_back({.sub_object = sub_object, .face = face});
}

ProgMeshSubObject* ProgMeshObject::checked_sub_object(std::uint32_t group_value, std::uint32_t sub_value) const {
    if (static_cast<std::int32_t>(group_value) < 0) {
        ChunkedFile::throw_cannot_read_data_message("Invalid sub object index");
    }
    auto const group_count = groups.size();
    if (static_cast<std::int32_t>(group_value) >= static_cast<std::int32_t>(group_count)) {
        ChunkedFile::throw_cannot_read_data_message("Invalid sub object index");
    }
    if (static_cast<std::int32_t>(sub_value) < 0) {
        ChunkedFile::throw_cannot_read_data_message("Invalid face list index");
    }
    auto* const group = groups[group_value].get();
    if (static_cast<std::size_t>(sub_value) >= group->sub_objects.size()) {
        ChunkedFile::throw_cannot_read_data_message("Invalid face list index");
    }
    return group->sub_objects[sub_value];
}

void ProgMeshObject::add_collapse(std::unique_ptr<ProgMeshCollapse> collapse) {
    collapses.push_back(std::move(collapse));
}

void ProgMeshCollapse::add_vertex_change(ProgMeshSubObject* sub_object, std::int32_t face, std::int32_t corner, std::uint16_t collapsed_vertex) {
    vertex_changes.push_back({.sub_object = sub_object, .face = face, .corner = corner, .collapsed_vertex = collapsed_vertex});
}

void ProgMeshObject::build_index_buffers(std::vector<std::unique_ptr<ProgMeshIndexBuffer>>& buffers) const {
    buffers.clear();
    buffers.reserve(sub_objects.size());
    for (std::size_t position = 0; position != sub_objects.size(); ++position) {
        auto& sub_object = *sub_objects[position];
        auto visible = false;
        for (auto const& face : sub_object.faces) {
            if (!face.removed) {
                visible = true;
                break;
            }
        }
        std::unique_ptr<ProgMeshIndexBuffer> created;
        if (visible) {
            auto const& layout = *sub_object.source->entry;
            std::shared_ptr<Shader> const shader = layout.shader;
            created = std::make_unique<ProgMeshIndexBuffer>(shader, layout.vertex_buffer, sub_object);
        }
        buffers.push_back(std::move(created));
    }
}

bool ProgMeshObject::unsigned_lower(std::int32_t left, std::int32_t right) {
    return static_cast<std::uint32_t>(left) < static_cast<std::uint32_t>(right);
}

std::int32_t ProgMeshObject::nearest_index_list(std::int32_t target_level) const {
    constexpr std::array<std::size_t, 6> SEARCH_ORDER = {0, 5, 4, 3, 2, 1};
    for (auto const candidate : SEARCH_ORDER) {
        auto const difference =
            static_cast<std::int32_t>(static_cast<std::uint32_t>(index_counts[candidate]) - static_cast<std::uint32_t>(target_level));
        if (difference == 0) {
            return static_cast<std::int32_t>(candidate);
        }
    }
    std::array<std::int32_t, 6> distances;
    for (std::size_t candidate = 0; candidate != distances.size(); ++candidate) {
        distances[candidate] = wrapped_absolute(
            static_cast<std::int32_t>(static_cast<std::uint32_t>(index_counts[candidate]) - static_cast<std::uint32_t>(target_level)));
    }
    auto best = std::min(distances[5], distances[0]);
    auto selected = unsigned_lower(distances[5], distances[0]) ? 5 : 0;
    for (std::int32_t candidate = 4; candidate >= 2; --candidate) {
        auto const distance = distances[static_cast<std::size_t>(candidate)];
        selected = unsigned_lower(distance, best) ? candidate : selected;
        best = std::min(distance, best);
    }
    selected = unsigned_lower(distances[1], best) ? 1 : selected;
    best = std::min(distances[1], best);
    return unsigned_lower(distances[0], best) ? 0 : selected;
}

void ProgMeshObject::advance_index_list_level(std::int32_t selected, std::int32_t from_level, std::int32_t to_level) {
    auto* const table = collapse_table.data();
    auto* const lists = index_lists[static_cast<std::size_t>(selected)].data();
    auto step = static_cast<std::int64_t>(from_level);
    auto const end = static_cast<std::int64_t>(to_level);
    do {
        auto const* record = table + static_cast<std::int64_t>(table[step]);
        if (*record >= 0) {
            for (;;) {
                auto* const list = lists[static_cast<std::uint32_t>(*record)].get();
                auto const* field = record + 1;
                while (*field >= 0) {
                    auto const collapsed = static_cast<std::uint16_t>(static_cast<std::uint32_t>(field[1]) >> 16);
                    list->indices[static_cast<std::uint32_t>(*field)] = collapsed;
                    field += 2;
                }
                list->index_count = list->index_count - field[1];
                record = field + 4;
                if (*record < 0) {
                    break;
                }
            }
        }
        ++step;
    } while (step != end);
}

void ProgMeshObject::retreat_index_list_level(std::int32_t selected, std::int32_t from_level, std::int32_t to_level) {
    auto* const table = collapse_table.data();
    auto* const lists = index_lists[static_cast<std::size_t>(selected)].data();
    auto count = static_cast<std::int64_t>(from_level);
    auto const end = static_cast<std::int64_t>(to_level);
    do {
        auto const* record = table + static_cast<std::int64_t>(table[count - 1]);
        --count;
        while (*record >= 0) {
            auto* const list = lists[static_cast<std::uint32_t>(*record)].get();
            auto const* packed = record + 2;
            auto corner = record[1];
            auto const* field = record + 1;
            if (corner >= 0) {
                auto* const owned = list->indices.data();
                for (;;) {
                    owned[static_cast<std::uint32_t>(corner)] = static_cast<std::uint16_t>(static_cast<std::uint32_t>(*packed) & 0xffff);
                    field = packed + 1;
                    corner = *field;
                    packed = field + 1;
                    if (corner < 0) {
                        break;
                    }
                }
            }
            list->index_count = list->index_count + *packed;
            record = field + 4;
        }
    } while (count > end);
}

namespace {
constexpr std::size_t FACES_PER_SUB_OBJECT_LIMIT = 0x5555;

ProgMeshSubObject* find_open_sub_object(ProgMeshGroup* group, RefObject* material) {
    for (auto* const candidate : group->sub_objects) {
        if (candidate->material.get() != material) {
            continue;
        }
        if (candidate->faces.size() < FACES_PER_SUB_OBJECT_LIMIT) {
            return candidate;
        }
    }
    return nullptr;
}
}

ProgMeshGroup* ProgMeshObject::append_group(MeshBase* mesh) {
    auto group_guard = std::make_unique<ProgMeshGroup>(ProgMeshGroup{.object = this, .mesh = mesh});
    auto* const group = group_guard.get();
    groups.push_back(std::move(group_guard));
    return group;
}

void ProgMeshObject::collect_triangles(ProgMeshGroup* group, MeshBase* mesh) {
    auto const triangle_total = mesh->node_container()->face_count();
    if (triangle_total < 1) {
        return;
    }
    for (std::int32_t triangle_position = 0; triangle_position != triangle_total; ++triangle_position) {
        auto const* const triangle = mesh->node_container()->face(triangle_position);
        auto* sub_object = find_open_sub_object(group, triangle->material.get());
        if (sub_object == nullptr) {
            auto sub_object_guard = std::make_unique<ProgMeshSubObject>(triangle->material.get(), mesh);
            sub_object = sub_object_guard.get();
            group->sub_objects.push_back(sub_object);
            sub_objects.push_back(std::move(sub_object_guard));
        }
        ProgMeshFace face;
        face.source_points = {static_cast<std::uint32_t>(triangle->vertices[0]), static_cast<std::uint32_t>(triangle->vertices[1]),
                              static_cast<std::uint32_t>(triangle->vertices[2])};
        face.vertices = {0xffff, 0xffff, 0xffff};
        face.removed = false;
        sub_object->faces.push_back(face);
    }
}

void ProgMeshObject::build_from_model(JobState* job_state, Model* source_model) {
    RendererContextAcquisition const acquisition(Renderer::instance());
    auto* const context = acquisition.lock.context;
    set_model(source_model);
    for (auto const& mesh : source_model->meshes) {
        vertex_count += mesh->get_vertex_count();
        face_count += mesh->node_container()->face_count();
        auto* const group = append_group(mesh.get());
        collect_triangles(group, mesh.get());
    }
    for (auto const& group : groups) {
        auto* const mesh = group->mesh;
        ASSERT(mesh != nullptr);
        for (auto* const sub_object : group->sub_objects) {
            sub_object->index_faces();
            auto const point_count = sub_object->source_points.size();
            ASSERT(point_count <= UINT16_MAX);
            auto shader_flags = creation_shader_flags;
            auto shader = create_material_shader(*job_state, static_cast<Material*>(sub_object->material.get()), source_model->source_path,
                                                 nullptr, &shader_flags, 0);
            ASSERT(shader != nullptr);
            auto const vertex_total = static_cast<std::uint16_t>(point_count);
            std::shared_ptr<VertexBuffer> vertex_buffer;
            {
                std::shared_ptr<Shader> const shader_argument = shader;
                vertex_buffer = create_pooled_vertex_buffer(shader_argument, vertex_total, 0);
            }
            ASSERT(vertex_buffer != nullptr);
            auto const count = static_cast<std::int32_t>(point_count);
            std::int32_t first_vertex = 0;
            auto writer = vertex_buffer->allocate_vertices(context, count, &first_vertex);
            {
                VertexConversionScratch scratch;
                for (std::uint32_t vertex_position = 0; vertex_position != static_cast<std::uint32_t>(count); ++vertex_position) {
                    shader->setup.vertex_elements.write_vertex_attributes(mesh, &scratch, &writer,
                                            static_cast<std::int32_t>(sub_object->source_points[vertex_position]),
                                            first_vertex + static_cast<std::int32_t>(vertex_position), nullptr, nullptr, nullptr, 0);
                }
            }
            vertex_buffer->commit_vertices(context, &writer);
            auto node = std::make_unique<RenderObjectBufferNode>(vertex_buffer, first_vertex, count, std::shared_ptr<IndexBuffer>(), 0, 0);
            node->next = std::move(buffer_nodes);
            buffer_nodes = std::move(node);
            for (auto& face : sub_object->faces) {
                face.vertices[0] = static_cast<std::uint16_t>(face.vertices[0] + first_vertex);
                face.vertices[1] = static_cast<std::uint16_t>(face.vertices[1] + first_vertex);
                face.vertices[2] = static_cast<std::uint16_t>(face.vertices[2] + first_vertex);
            }
            sub_object->source = std::make_unique<RenderObjectListNode>(vertex_buffer, shader.get());
            sub_object->base_vertex = static_cast<std::uint16_t>(first_vertex);
        }
    }
    for (auto const& node : source_model->nodes) {
        if (node->owner == nullptr) {
            continue;
        }
        for (auto const& group : groups) {
            if (node->owner->mesh.get() != group->mesh) {
                continue;
            }
            auto const node_flags = flags | GameObjectFlag::child_object;
            IntrusivePointer<ProgMeshCreationNodeObject> const creation_node(new ProgMeshCreationNodeObject(group.get(), node.get(), &node_flags, this));
            add_child(creation_node.get());
        }
    }
}
}
