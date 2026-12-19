#include "engine/prog_mesh_creation.hpp"

#include "engine/allege.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/model.hpp"
#include "engine/moving_object.hpp"
#include "engine/node.hpp"
#include "engine/node_owner.hpp"
#include "engine/p_mesh_edge.hpp"
#include "engine/p_mesh_face.hpp"
#include "engine/p_mesh_vertex.hpp"
#include "engine/prog_mesh_collapse.hpp"
#include "engine/prog_mesh_object.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace engine {

template <typename Element>
Element* PMeshPool<Element>::allocate() {
    if (!free_elements.empty()) {
        auto* const element = free_elements.back();
        free_elements.pop_back();
        return element;
    }
    if (remaining != 0) {
        ASSERT(!chunks.empty());
        auto* const element = chunks.back().get() + (chunk_size - remaining);
        --remaining;
        return element;
    }
    auto* const first_element = chunks.emplace_back(std::make_unique<Element[]>(chunk_size)).get();
    remaining = chunk_size - 1;
    return first_element;
}

template PMeshEdge* PMeshPool<PMeshEdge>::allocate();
template PMeshVertex* PMeshPool<PMeshVertex>::allocate();

namespace {

constexpr std::array<double, 7> INITIAL_COST_WEIGHTS = {1.003, 0.0002, 1.002, 0.5, 1.0002, 0.5, 1.0};
constexpr std::size_t FACE_SIZE_FOR_LOG = 0x68;

}

void ProgMeshCreation::release_object() {
    if (object == nullptr) {
        return;
    }
    object->remove_from_octree();
    object.reset();
}

void ProgMeshCreation::clear_progress() {
    converted = false;
    lod_settings.count = 0;
    for (auto& entry : lod_settings.entries) {
        entry.relative_collapse = 0;
        entry.distance = 0;
        entry.level = 0;
    }
    lod_settings.discrete_mode = true;
}

ProgMeshCreation::ProgMeshCreation(bool verbose_logging) : cost_weights(INITIAL_COST_WEIGHTS), tolerance(0.01f), verbose(verbose_logging) {
    clear_progress();
    if (!verbose_logging) {
        return;
    }
    log_notice("Sizeof: Face=%zu Vertex=%zu Edge=%zu\n", FACE_SIZE_FOR_LOG, sizeof(PMeshVertex), sizeof(PMeshEdge));
}

void ProgMeshCreation::reset() {
    release_object();
    structure.reset();
    clear_progress();
}

ProgMeshCreation::~ProgMeshCreation() {
    release_object();
    structure.reset();
    clear_progress();
}

bool ProgMeshCreation::write(JobState* job_state, File* file) const {
    if (object == nullptr || file == nullptr || !converted) {
        return false;
    }
    return object->write(job_state, file);
}

void ProgMeshCreation::add_kept_name(char const* name) {
    kept_names.emplace_back(name);
}

void ProgMeshCreation::clear_kept_names() {
    kept_names.clear();
}

bool ProgMeshCreation::prepare_levels(JobState* job_state, FilePath const* path) {
    auto const loaded = lod_settings.load(job_state, path);
    if (!loaded || object == nullptr) {
        return loaded;
    }
    object->reset_distance_levels();
    for (std::int64_t index = 0; index < lod_settings.count; ++index) {
        auto const& setting = lod_settings.entries[index];
        auto const level = object->level_for_relative_collapse(setting.relative_collapse);
        object->add_distance_level(level, static_cast<float>(setting.distance * setting.distance));
    }
    object->set_discrete_levels(lod_settings.discrete_mode);
    return loaded;
}

bool ProgMeshCreation::collapse_next_edge() {
    auto* const mesh = structure.get();
    if (mesh == nullptr) {
        return false;
    }
    if (converted) {
        return false;
    }
    PMeshEdge* edge = nullptr;
    bool direction = false;
    mesh->find_cheapest_edge(&edge, &direction);
    if (edge == nullptr) {
        converted = true;
        object->reorder_faces();
        structure.reset();
        return false;
    }
    auto collapse = std::make_unique<ProgMeshCollapse>();
    auto const source_index = static_cast<std::size_t>(direction);
    auto const target_index = static_cast<std::size_t>(source_index == 0);
    mesh->collapse_edge(nullptr, edge, edge->vertices[source_index], edge->vertices[target_index], collapse.get());
    object->add_collapse(std::move(collapse));
    object->set_level(static_cast<std::int32_t>(object->collapses.size()));
    return true;
}

namespace {
constexpr std::size_t FACE_COUNT_LIMIT = 0x7ffffffe;

constexpr std::size_t POOL_CHUNK_SIZE = 0x200;

struct WarningFlagScope {
    JobState* job_state;
    bool previous;

    explicit WarningFlagScope(JobState* state) : job_state(state), previous(state->content().errors_as_warnings) {
        state->content().errors_as_warnings = true;
    }

    WarningFlagScope(WarningFlagScope const&) = delete;
    WarningFlagScope& operator=(WarningFlagScope const&) = delete;

    ~WarningFlagScope() {
        job_state->content().errors_as_warnings = previous;
    }
};

struct VertexKey {
    Vector3<float> position;
    MeshBase* mesh;
};

struct VertexKeyLess {
    bool operator()(VertexKey const& left, VertexKey const& right) const {
        if (left.mesh != right.mesh) {
            return left.mesh < right.mesh;
        }
        if (left.position.x != right.position.x) {
            return left.position.x < right.position.x;
        }
        if (left.position.y != right.position.y) {
            return left.position.y < right.position.y;
        }
        return left.position.z < right.position.z;
    }
};

using VertexMap = std::map<VertexKey, PMeshVertex*, VertexKeyLess>;

using EdgeKey = std::pair<PMeshVertex const*, PMeshVertex const*>;

using EdgeMap = std::map<EdgeKey, PMeshEdge*>;

EdgeKey edge_key(PMeshVertex* first, PMeshVertex* second) {
    return std::less<PMeshVertex const*>{}(second, first) ? EdgeKey{second, first} : EdgeKey{first, second};
}
}

std::unique_ptr<PMeshStructure> ProgMeshCreation::create_structure() const {
    auto created = std::make_unique<PMeshStructure>();
    created->cost_weights = cost_weights;
    created->tolerance = tolerance;
    created->edge_pool.chunk_size = POOL_CHUNK_SIZE;
    created->vertex_pool.chunk_size = POOL_CHUNK_SIZE;
    created->face_chunk_size = POOL_CHUNK_SIZE;
    return created;
}

bool ProgMeshCreation::group_is_kept(Model* model, ProgMeshGroup const* group) const {
    for (auto const& node : model->nodes) {
        auto const* const owner = node->owner.get();
        if (owner == nullptr) {
            continue;
        }
        if (owner->mesh.get() != group->mesh) {
            continue;
        }
        if (kept_names.empty()) {
            continue;
        }
        for (auto const& kept_name : kept_names) {
            if (starts_with(node->name.c_str(), kept_name.c_str())) {
                return true;
            }
        }
    }
    return false;
}

void ProgMeshCreation::log_vertex_phase(std::uint32_t start) const {
    auto const finished = static_cast<std::uint32_t>(System::milliseconds());
    std::int32_t unique_count = 0;
    for (auto const* vertex = structure->vertex_list; vertex != nullptr; vertex = vertex->next) {
        ++unique_count;
    }
    log_notice("%d unique vertices found (%d ms needed).\n", unique_count, static_cast<std::int32_t>(finished - start));
}

void ProgMeshCreation::create(JobState* job_state, Model* model, Matrix4x3rm<float> const* transform) {
    reset();
    if (verbose) {
        log_notice("Converting object to internal format, please wait...\n");
    }
    auto const start = static_cast<std::uint32_t>(System::milliseconds());
    ShaderFlag const creation_shader_flags{};
    GameObjectFlag const construction_flags{};
    object.reset(new ProgMeshObject(&creation_shader_flags, &construction_flags));
    {
        WarningFlagScope const warning_scope(job_state);
        object->build_from_model(job_state, model);
    }
    object->set_local_frame(transform);
    object->update_hierarchy(false, false, 0);
    object->add_to_octree();
    build_structure(object.get());
    auto const finished = static_cast<std::uint32_t>(System::milliseconds());
    if (verbose) {
        log_notice("finished converting (%d ms needed).\n", static_cast<std::int32_t>(finished - start));
    }
}

void ProgMeshCreation::build_structure(ProgMeshObject* converted_object) {
    if (verbose) {
        log_notice("%d vertices\n", converted_object->vertex_count);
        log_notice("%d faces\n", converted_object->face_count);
        log_leveled(LogLevel::notice, "%s", "\n");
        log_leveled(LogLevel::notice, "%s\n", "Building PMesh structure...");
    }
    structure = create_structure();
    std::uint32_t phase_start = 0;
    if (verbose) {
        log_notice("Looking for duplicate vertices...\n");
        phase_start = static_cast<std::uint32_t>(System::milliseconds());
    }
    VertexMap vertices_by_position;
    for (auto const& group : converted_object->groups) {
        auto* const mesh = group->mesh;
        auto const vertex_total = mesh->get_vertex_count();
        for (std::int32_t vertex_position = 0; vertex_position < vertex_total; ++vertex_position) {
            Vector3<float> position;
            mesh->get_vertex_position(static_cast<std::uint32_t>(vertex_position), &position);
            auto const key = VertexKey{.position = position, .mesh = mesh};
            if (vertices_by_position.find(key) != vertices_by_position.end()) {
                continue;
            }
            auto* const vertex = structure->vertex_pool.allocate();
            vertex->next = nullptr;
            vertex->position = position;
            vertex->faces.clear();
            vertex->edges.clear();
            vertex->removed = false;
            vertex->next = structure->vertex_list;
            structure->vertex_list = vertex;
            vertices_by_position.emplace(key, vertex);
        }
    }
    if (verbose) {
        log_vertex_phase(phase_start);
        log_notice("Looking for edges...\n");
        phase_start = static_cast<std::uint32_t>(System::milliseconds());
    }
    EdgeMap edges_by_vertices;
    auto const find_vertex = [&vertices_by_position](MeshBase* mesh, Vector3<float> const& position) -> PMeshVertex* {
        auto const found = vertices_by_position.find(VertexKey{.position = position, .mesh = mesh});
        return found == vertices_by_position.end() ? nullptr : found->second;
    };
    auto* const model = converted_object->model.get();
    for (auto const& group : converted_object->groups) {
        auto const active = !group_is_kept(model, group.get());
        for (auto* const sub_object : group->sub_objects) {
            auto const face_total = sub_object->faces.size();
            ASSERT(face_total <= FACE_COUNT_LIMIT);
            auto* const mesh = sub_object->mesh;
            for (std::size_t face_position = 0; face_position != face_total; ++face_position) {
                auto const& record = sub_object->faces[face_position];
                auto const first_index = record.source_points[0];
                auto const second_index = record.source_points[1];
                auto const third_index = record.source_points[2];
                Vector3<float> position;
                mesh->get_vertex_position(first_index, &position);
                auto* const first_vertex = find_vertex(mesh, position);
                mesh->get_vertex_position(second_index, &position);
                auto* const second_vertex = find_vertex(mesh, position);
                mesh->get_vertex_position(third_index, &position);
                auto* const third_vertex = find_vertex(mesh, position);
                if (first_vertex == second_vertex || second_vertex == third_vertex || first_vertex == third_vertex) {
                    continue;
                }
                auto* const face = structure->allocate_face();
                face->vertices = {first_vertex, second_vertex, third_vertex};
                face->vertex_indices = {static_cast<std::int32_t>(first_index), static_cast<std::int32_t>(second_index),
                                        static_cast<std::int32_t>(third_index)};
                face->corner_values = record.vertices;
                face->edges = {};
                face->owner = sub_object;
                face->sub_object_face = static_cast<std::int32_t>(face_position);
                std::array<Vector3<float>, 3> corner_positions;
                mesh->get_vertex_position(first_index, &corner_positions[0]);
                mesh->get_vertex_position(static_cast<std::uint32_t>(face->vertex_indices[1]), &corner_positions[1]);
                mesh->get_vertex_position(static_cast<std::uint32_t>(face->vertex_indices[2]), &corner_positions[2]);
                Plane<float> plane;
                plane.set_from_points(corner_positions[0], corner_positions[1], corner_positions[2], true);
                face->normal = plane.normal;
                first_vertex->faces.push_back(face);
                second_vertex->faces.push_back(face);
                third_vertex->faces.push_back(face);
                auto const first_key = edge_key(first_vertex, second_vertex);
                auto const second_key = edge_key(second_vertex, third_vertex);
                auto const third_key = edge_key(third_vertex, first_vertex);
                auto const first_found = edges_by_vertices.find(first_key);
                auto const has_first = first_found != edges_by_vertices.end();
                if (has_first) {
                    first_found->second->faces.push_back(face);
                    face->insert_edge_slot(first_found->second);
                }
                auto const second_found = edges_by_vertices.find(second_key);
                auto const has_second = second_found != edges_by_vertices.end();
                if (has_second) {
                    second_found->second->faces.push_back(face);
                    face->insert_edge_slot(second_found->second);
                }
                auto const third_found = edges_by_vertices.find(third_key);
                auto const has_third = third_found != edges_by_vertices.end();
                if (has_third) {
                    third_found->second->faces.push_back(face);
                    face->insert_edge_slot(third_found->second);
                }
                if (!has_first) {
                    auto* const edge = structure->add_edge(first_vertex, second_vertex, face, active);
                    first_vertex->edges.push_back(edge);
                    second_vertex->edges.push_back(edge);
                    face->insert_edge_slot(edge);
                    edges_by_vertices.emplace(first_key, edge);
                }
                if (!has_second) {
                    auto* const edge = structure->add_edge(second_vertex, third_vertex, face, active);
                    second_vertex->edges.push_back(edge);
                    third_vertex->edges.push_back(edge);
                    face->insert_edge_slot(edge);
                    edges_by_vertices.emplace(second_key, edge);
                }
                if (!has_third) {
                    auto* const edge = structure->add_edge(third_vertex, first_vertex, face, active);
                    third_vertex->edges.push_back(edge);
                    first_vertex->edges.push_back(edge);
                    face->insert_edge_slot(edge);
                    edges_by_vertices.emplace(third_key, edge);
                }
            }
        }
    }
    if (verbose) {
        auto const finished = static_cast<std::uint32_t>(System::milliseconds());
        auto const edge_count = structure->inactive_edges.size() + structure->active_edges.size();
        log_notice("%d edges found (%d ms needed).\n", static_cast<std::int32_t>(edge_count), static_cast<std::int32_t>(finished - phase_start));
        log_notice("...PMeshStructure complete!\n");
    }
}
}
