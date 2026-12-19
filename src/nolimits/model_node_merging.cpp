#include "nolimits/model_node_merging.hpp"

#include "engine/allege.hpp"
#include "engine/face_list.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/node.hpp"
#include "engine/node_owner.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/model_post_processing.hpp"
#include "nolimits/node_parent_less.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace nolimits {
namespace {

constexpr std::array<char const*, 37> EXCLUDED_PREFIXES = {
    "HARNESS",   "WHEEL",    "AWHEEL",   "BWHEEL",    "CWHEEL",    "GEARPVTL",  "GEARPVTR",  "GEARPVTC", "GEARYAWC",
    "GEARPCHL",  "GEARPCHR", "GEARASTBAR", "XSEAT",   "XGEARBAR",  "XGEARPVTL", "XGEARPVTR", "XGEARPCHL", "XGEARPCHR",
    "SWINGCAR",  "SWINGRODL", "SWINGRODR", "SWINGCYLL", "SWINGCYLR", "FLYCAR",   "FLYBOLTA",  "FLYBOLTB", "FLYCYLA",
    "FLYCYLB",   "FLYCYLC",  "FLYRODA",  "FLYRODB",   "FLYRODC",   "FLYLFTR",   "FLYCPLR",   "AVGBALBARL", "AVGBALBARR",
    nullptr,
};

constexpr std::size_t MOVING_PART_PREFIX_COUNT = 31;

bool starts_with_excluded_prefix(std::string const& name) {
    for (auto const* prefix : std::span(EXCLUDED_PREFIXES).first(EXCLUDED_PREFIXES.size() - 1)) {
        if (engine::starts_with(name.c_str(), prefix)) {
            return true;
        }
    }
    return false;
}

bool starts_with_listed_prefix(std::string const& name, char const* const* prefixes) {
    for (auto const* const* prefix = prefixes; *prefix != nullptr; ++prefix) {
        if (engine::starts_with(name.c_str(), *prefix)) {
            return true;
        }
    }
    return false;
}

bool is_ancestor_excluded(engine::Node const* node) {
    for (auto const* ancestor = node; ancestor != nullptr; ancestor = ancestor->parent.get()) {
        if (starts_with_excluded_prefix(ancestor->name)) {
            return true;
        }
    }
    return false;
}

bool accepts_node(engine::Model* model, engine::Node* node, engine::MeshBase* mesh, bool require_static, char const* name_prefix,
                  char const* const* excluded) {
    auto const& name = node->name;
    if (name_prefix != nullptr) {
        if (!engine::starts_with(name.c_str(), name_prefix)) {
            return false;
        }
        if (excluded != nullptr && *excluded != nullptr && starts_with_listed_prefix(name, excluded)) {
            return false;
        }
    } else if (excluded != nullptr && *excluded != nullptr && starts_with_listed_prefix(name, excluded)) {
        return false;
    }
    if (model->node_count_of_mesh(mesh) != 1) {
        return false;
    }
    auto const has_children = model->has_child_node(node);
    if (!require_static) {
        return !has_children;
    }
    double minimum;
    double maximum;
    auto const animated = node->time_range(&minimum, &maximum);
    return !(animated | has_children);
}

void merge_group(engine::Model* model, std::vector<NodeReference> const& candidates, std::size_t first, std::size_t last, engine::Node* parent,
                 char const* group_name) {
    std::int32_t total_vertices = 0;
    std::int32_t total_triangles = 0;
    for (auto index = first; index != last; ++index) {
        auto* const node = candidates[index].get();
        auto* const mesh = node->owner->mesh.get();
        mesh->bake_node_transform(node, parent != nullptr, nullptr);
        total_vertices += mesh->get_vertex_count();
        total_triangles += mesh->node_container()->face_count();
    }
    if (total_vertices == 0 || total_triangles == 0) {
        return;
    }
    auto merged = engine::create_standard_mesh();
    merged->resize_vertices(total_vertices, 0);
    merged->resize_node_entries(total_triangles, 0);
    merged->set_name_text(group_name);
    std::int32_t vertex_offset = 0;
    std::int32_t triangle_offset = 0;
    for (auto index = first; index != last; ++index) {
        auto* const node = candidates[index].get();
        auto const held = engine::IntrusivePointer<engine::MeshBase>::retained(node->owner->mesh.get());
        auto* const mesh = held.get();
        auto const source_vertices = mesh->get_vertex_count();
        for (std::int32_t vertex_index = 0; vertex_index < source_vertices; ++vertex_index) {
            engine::Vertex vertex;
            mesh->get_vertex(static_cast<std::uint32_t>(vertex_index), &vertex);
            merged->set_vertex(vertex_offset + vertex_index, vertex);
        }
        auto const source_triangles = mesh->node_container()->face_count();
        for (std::int32_t triangle_index = 0; triangle_index < source_triangles; ++triangle_index) {
            auto* const source = mesh->node_container()->face(static_cast<std::uint32_t>(triangle_index));
            auto* const target = merged->node_container()->face(static_cast<std::uint32_t>(triangle_offset + triangle_index));
            *target = *source;
            target->vertices[0] += vertex_offset;
            target->vertices[1] += vertex_offset;
            target->vertices[2] += vertex_offset;
        }
        auto const appended_triangles = mesh->node_container()->face_count();
        auto const appended_vertices = mesh->get_vertex_count();
        model->remove_node_object(node);
        model->remove_mesh_object(mesh);
        triangle_offset += appended_triangles;
        vertex_offset += appended_vertices;
    }
    model->add_mesh(merged.get());
    auto created = model->create_mesh_node(merged.get());
    created->assign_parent(parent);
}
}

void merge_nodes_sharing_parent(engine::Model* model, bool require_static, char const* name_prefix, char const* const* excluded) {
    std::vector<NodeReference> candidates;
    auto const count = static_cast<std::int32_t>(model->node_count());
    for (std::int32_t index = 0; index < count; ++index) {
        auto const node = model->node_reference(index);
        auto* const owner = node->owner.get();
        if (owner == nullptr) {
            continue;
        }
        if (owner->mesh == nullptr) {
            continue;
        }
        auto const held = engine::IntrusivePointer<engine::MeshBase>::retained(node->owner->mesh.get());
        if (accepts_node(model, node.get(), held.get(), require_static, name_prefix, excluded)) {
            candidates.push_back(NodeReference::retained(node.get()));
        }
    }
    if (require_static) {
        std::sort(candidates.begin(), candidates.end(), NodeParentLess{});
    }
    if (candidates.empty()) {
        return;
    }
    auto const group_name = name_prefix == nullptr ? "static" : name_prefix;
    auto const total = candidates.size();
    std::size_t first = 0;
    while (first != total) {
        auto parent = NodeReference::retained(nullptr);
        std::size_t last = total;
        if (require_static) {
            parent = NodeReference::retained(candidates[first]->parent.get());
            ASSERT(std::find_if(candidates.begin(), candidates.end(), [&](NodeReference const& candidate) { return candidate.get() == parent.get(); }) == candidates.end());
            last = first;
            while (true) {
                if (last == total - 1) {
                    last = total;
                    break;
                }
                auto const* const next_parent = candidates[last + 1]->parent.get();
                ++last;
                if (next_parent != parent.get()) {
                    break;
                }
            }
        }
        if (last - first >= 2) {
            merge_group(model, candidates, first, last, parent.get(), group_name);
        }
        first = last;
    }
}

void flatten_model_nodes(engine::Model* model) {
    auto const moving_parts = std::span(EXCLUDED_PREFIXES).subspan(5, MOVING_PART_PREFIX_COUNT);
    auto previous_count = static_cast<std::int32_t>(model->node_count());
    bool repeat;
    do {
        for (auto const* prefix : moving_parts) {
            merge_nodes_sharing_parent(model, true, prefix, nullptr);
        }
        auto const current_count = static_cast<std::int32_t>(model->node_count());
        repeat = current_count < previous_count;
        previous_count = current_count;
    } while (repeat);
    auto const count = static_cast<std::int32_t>(model->node_count());
    for (std::int32_t position = count; position >= 1; --position) {
        auto const node = NodeReference::retained(model->node_at(position - 1));
        auto* const owner = node->owner.get();
        if (owner == nullptr) {
            continue;
        }
        auto const parent = NodeReference::retained(node->parent.get());
        if (parent.get() == nullptr) {
            continue;
        }
        if (model->has_child_node(node.get())) {
            continue;
        }
        if (starts_with_excluded_prefix(node->name)) {
            continue;
        }
        double minimum;
        double maximum;
        if (node->time_range(&minimum, &maximum)) {
            continue;
        }
        if (is_ancestor_excluded(parent.get())) {
            continue;
        }
        if (owner->mesh != nullptr) {
            node->owner->mesh->bake_node_transform(node.get(), false, nullptr);
        }
        node->assign_parent(nullptr);
        node->resize_rotation_keys(0, false);
        node->resize_scale_keys(0, false);
        node->resize_translation_keys(0, false);
        node->set_pivot(engine::Vector3<float>{});
        node->build_key_caches();
    }
    bool removed;
    do {
        removed = false;
        auto const node_total = static_cast<std::int32_t>(model->node_count());
        for (std::int32_t position = node_total + 1; position > 1; --position) {
            auto const index = position - 2;
            auto* const node = model->node_at(index);
            if (node->owner != nullptr || node->light != nullptr || node->camera_transform != nullptr) {
                continue;
            }
            if (model->has_child_node(node) || model->is_bone_node(node)) {
                continue;
            }
            node->assign_parent(nullptr);
            model->remove_node(index, 0);
            removed = true;
        }
    } while (removed && static_cast<std::int32_t>(model->node_count()) >= 1);
    auto last_count = static_cast<std::int32_t>(model->node_count());
    bool again;
    do {
        merge_nodes_sharing_parent(model, true, nullptr, EXCLUDED_PREFIXES.data());
        auto const current_count = static_cast<std::int32_t>(model->node_count());
        again = current_count < last_count;
        last_count = current_count;
    } while (again);
}
}
