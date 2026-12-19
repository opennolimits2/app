#include "engine/render_object.hpp"

#include "engine/allege.hpp"
#include "engine/face_list.hpp"
#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "engine/index_buffer.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_used_in_scope.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/matrix.hpp"
#include "engine/mesh_strip.hpp"
#include "engine/model.hpp"
#include "engine/model_loader.hpp"
#include "engine/moving_mesh_object.hpp"
#include "engine/node_cache.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_object_buffer_node.hpp"
#include "engine/render_submission.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/scene_model_game_object.hpp"
#include "engine/shader.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/unit_interval.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/vertex_buffer_writer.hpp"
#include "engine/vertex_conversion_scratch.hpp"
#include "engine/vertex_input_layout.hpp"
#include "engine/view_state.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <forward_list>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::int32_t blended_level = 0x40000000;
constexpr std::int32_t MAXIMUM_FADE_STEP = 0xfffff;
}

std::int32_t RenderObject::select_level_of_detail_at(ViewState const& view, Vector3<float> const& position) const {
    std::uint32_t const count = level_of_detail_count;
    if (count == 0) {
        return -1;
    }
    std::uint32_t const limit = level_of_detail_limit;
    if (limit == 0) {
        return 0;
    }
    auto const distance = view.level_of_detail_distance(position);
    if (!has_flag(flags, GameObjectFlag::fades_levels_of_detail)) {
        for (std::uint32_t index = 0; index < count; ++index) {
            if (index == limit) {
                return static_cast<std::int32_t>(limit);
            }
            if (distance < levels_of_detail[index].distance) {
                return static_cast<std::int32_t>(index);
            }
        }
        return -1;
    }
    std::int32_t beyond = -1;
    auto level = count;
    for (std::uint32_t index = 0; index < count; ++index) {
        if (index == limit) {
            level = limit;
            break;
        }
        auto const level_distance = levels_of_detail[index].distance;
        if (distance < level_distance) {
            level = index;
            break;
        }
        auto const last_without_fade = index == count - 1 && !has_flag(flags, GameObjectFlag::fades_last_level_of_detail);
        if (last_without_fade && distance < level_distance * 4) {
            beyond = static_cast<std::int32_t>(index) + 0x40000001;
        }
    }
    if (level == count) {
        return beyond;
    }
    auto const& selected = levels_of_detail[level];
    auto const index = static_cast<std::int32_t>(level);
    if (!has_flag(flags, GameObjectFlag::fades_last_level_of_detail)) {
        if (!(distance > selected.fade_distance)) {
            return index + blended_level;
        }
        return index + 0x60000000;
    }
    auto const fading = index + 0x50000000;
    if (!(distance > selected.fade_distance)) {
        return fading;
    }
    auto const fraction = (distance - selected.fade_distance) / (selected.distance - selected.fade_distance);
    auto const scaled = clamp_to_unit_interval(fraction) * 1048575.0f;
    auto const rounded = static_cast<std::int32_t>(scaled + (scaled < 0 ? -0.49999988f : 0.5f));
    auto const step = rounded < MAXIMUM_FADE_STEP ? rounded : MAXIMUM_FADE_STEP;
    return fading + ((step > 0 ? step : 0) << 8);
}

std::int32_t RenderObject::select_level_of_detail(ViewState const& view) const {
    return select_level_of_detail_at(view, bounding_box.center);
}

namespace {
constexpr std::uint32_t fade_levels_flag = 0x40000000;
constexpr std::uint32_t encoded_fade_flag = 0x10000000;
constexpr std::uint32_t encoded_fade_mask = 0xfffff;
constexpr std::uint32_t ALPHA_BYTE_MASK = 0xff00;

bool node_is_drawn(RenderObjectListNode const* node, ViewState const* view) {
    if ((node->enabled_stages & view->stage_mask) == 0) {
        return false;
    }
    return view->pass_type != ViewPassType::shadow || node->has_depth_pass;
}

std::int32_t rounded_alpha(float fade) {
    auto const scaled = fade * 255.0f;
    auto const rounding = !(scaled >= 0.0f) ? -0.49999988f : 0.5f;
    return static_cast<std::int32_t>(scaled + rounding);
}
}

void RenderObject::render_for_owner(ViewState const* view, std::int32_t level_of_detail, MovingMeshObject* owner) const {
    auto const has_parts = has_flag(flags, GameObjectFlag::has_parts);
    auto any_drawn = false;
    auto const draw_list = [&](std::forward_list<RenderObjectListNode> const& list, std::uint32_t type) {
        for (auto const& entry : list) {
            auto const* const node = &entry;
            if (!node_is_drawn(node, view)) {
                continue;
            }
            if (!any_drawn) {
                auto& states = current_render_objects;
                states[0] = owner;
                states[1] = owner;
            }
            if (has_parts) {
                node->submit_with_bones(owner, static_cast<std::uint32_t>(bone_count), type);
            } else {
                node->submit(nullptr, type);
            }
            any_drawn = true;
        }
    };
    if ((static_cast<std::uint32_t>(level_of_detail) & fade_levels_flag) == 0) {
        auto const& list = level_lists[level_of_detail];
        if (list.empty()) {
            return;
        }
        draw_list(list, 0);
        if (any_drawn) {
            finish_object_render();
        }
        return;
    }
    float fade;
    std::uint8_t current_level;
    std::uint8_t next_level;
    if ((static_cast<std::uint32_t>(level_of_detail) & encoded_fade_flag) == 0) {
        LevelOfDetailFadeRequest request = {.frame = static_cast<std::uint32_t>(frame_number()),
                                            .level = static_cast<std::uint8_t>(level_of_detail),
                                            .reverse_fade_only = ((static_cast<std::uint32_t>(level_of_detail) >> 29) & 1) != 0,
                                            .entry_frame = 0xffffffff,
                                            .fade = std::bit_cast<float>(0xffffffff),
                                            .current_level = -1,
                                            .target_level = 0xff,
                                            .key = current_pass_key.packed()};
        if (!owner->update_level_of_detail_fade(&request)) {
            return;
        }
        current_level = static_cast<std::uint8_t>(request.current_level);
        next_level = request.target_level;
        fade = request.fade;
    } else {
        auto const encoded = (static_cast<std::uint32_t>(level_of_detail) >> 8) & encoded_fade_mask;
        auto const ratio = static_cast<float>(encoded) / 1048575.0f;
        auto const limited = std::fmin(ratio, 1.0f);
        fade = ratio > 0.0f ? limited : 0.0f;
        current_level = static_cast<std::uint8_t>(level_of_detail);
        next_level = static_cast<std::uint8_t>(level_of_detail + 1);
    }
    if (level_of_detail_count > current_level) {
        auto const& list = level_lists[current_level];
        if (!list.empty()) {
            if (!(fade > 0.0f)) {
                draw_list(list, 0);
            } else if (fade < 1.0f) {
                auto const type = static_cast<std::uint32_t>(rounded_alpha(fade)) << 8;
                if ((ALPHA_BYTE_MASK & ~type) != 0) {
                    draw_list(list, type);
                }
            }
        }
    }
    if (level_of_detail_count > next_level) {
        auto const& list = level_lists[next_level];
        if (!list.empty() && fade > 0.0f) {
            if (!(fade < 1.0f)) {
                draw_list(list, 0);
            } else {
                auto const alpha = static_cast<std::uint32_t>(rounded_alpha(fade));
                if ((alpha & 0xff) != 0) {
                    draw_list(list, 0xff & ~alpha);
                }
            }
        }
    }
    if (any_drawn) {
        finish_object_render();
    }
}

void RenderObject::render(ViewState const* view, std::int32_t requested_level_of_detail) {
    auto const level_of_detail = static_cast<std::uint8_t>(requested_level_of_detail);
    if (level_of_detail >= level_of_detail_count) {
        return;
    }
    auto const& list = level_lists[level_of_detail];
    if (list.empty()) {
        return;
    }
    auto any_drawn = false;
    for (auto const& entry : list) {
        auto const* const node = &entry;
        if ((view->stage_mask & node->enabled_stages) == 0) {
            continue;
        }
        if (!any_drawn) {
            set_current_render_object(this);
        }
        node->submit(nullptr, 0);
        any_drawn = true;
    }
    if (any_drawn) {
        current_render_objects[1] = nullptr;
    }
}

void release_render_object_buffer_nodes(RenderObjectBufferNodeOwner& head) {
    while (head != nullptr) {
        head->release_buffers();
        head = std::move(head->next);
    }
}

RenderObject::RenderObject(GameObjectFlag const& initial_flags) : GameObject(initial_flags) {
}

RenderObject::~RenderObject() {
    reset_level_lists();
    buffer_nodes.reset();
}

void RenderObject::reset_level_lists() {
    set_mesh(nullptr);
    for (auto& list : level_lists) {
        list.clear();
    }
    release_render_object_buffer_nodes(buffer_nodes);
    reset_local_bounds();
    level_of_detail_count = 0;
    level_of_detail_limit = 0;
}

namespace {
constexpr std::size_t MAXIMUM_TRIANGLES_PER_BATCH = 0x5555;

constexpr std::int32_t STRIP_CHUNK_LIMIT = 0x5555;

constexpr std::int32_t STRIP_CHUNK_SIZE = 0x5554;

constexpr std::size_t MAXIMUM_LEVELS = 6;

constexpr std::uint16_t LARGEST_PREFILL_VERTEX = 0xfffd;

struct BatchTriangle {
    StandardFace const* triangle = nullptr;
    std::uint8_t level = 0;
};

struct BatchStrip {
    std::unique_ptr<MeshStrip> strip;
    std::uint8_t level = 0;
};

struct RenderBatch {
    std::vector<BatchTriangle> triangles;
    std::vector<BatchStrip> strips;
    std::shared_ptr<Shader> shader;
    std::vector<std::int32_t> bone_table;
    std::array<std::int64_t, 0x40> bones{};
    std::int32_t bone_count = 0;
};

struct ScopedJobFlag {
    JobState* job;
    bool saved;

    explicit ScopedJobFlag(JobState* state) : job(state), saved(state->content().errors_as_warnings) {
        job->content().errors_as_warnings = true;
    }

    ScopedJobFlag(ScopedJobFlag const&) = delete;
    ScopedJobFlag& operator=(ScopedJobFlag const&) = delete;

    ~ScopedJobFlag() {
        job->content().errors_as_warnings = saved;
    }
};

struct ScopedRendererContext {
    RendererContext* context;
    bool locked = false;

    ScopedRendererContext() : context(RendererContext::acquire(Renderer::instance(), &locked)) {}

    ScopedRendererContext(ScopedRendererContext const&) = delete;
    ScopedRendererContext& operator=(ScopedRendererContext const&) = delete;

    ~ScopedRendererContext() {
        context->release(locked);
    }
};
}

void RenderObject::add_unique_material(std::vector<IntrusivePointer<RefObject>>& materials, RefObject* material) {
    for (auto const& held : materials) {
        if (held.get() == material) {
            return;
        }
    }
    materials.push_back(IntrusivePointer<RefObject>::retained(material));
}

std::size_t RenderObject::find_render_state(std::vector<std::shared_ptr<Shader>> const& render_states, Shader const* shader) {
    auto const found = std::find_if(render_states.begin(), render_states.end(), [&](auto const& candidate) { return candidate.get() == shader; });
    ASSERT(found != render_states.end());
    return static_cast<std::size_t>(found - render_states.begin());
}

void RenderObject::build_levels(JobState* job, ShaderFlag const* construction_flags, Model* model, MeshBase* mesh,
                                Matrix4x3rm<float> const* transform) {
    ModelLoader model_loader;
    auto const initial_flags = *construction_flags;
    std::map<IntrusivePointer<RefObject>, std::shared_ptr<Shader>, AddressOrder<RefObject>> material_map;
    std::vector<std::shared_ptr<Shader>> render_states;
    std::vector<IntrusivePointer<RefObject>> materials;
    std::vector<RenderBatch> batches;
    std::vector<std::uint16_t> local_indices;
    std::vector<std::int32_t> vertex_list;
    std::map<std::int32_t, std::uint16_t> vertex_remap;
    ScopedJobFlag job_flag(job);
    auto const bone_total = static_cast<std::int64_t>(mesh->part_count);
    auto* const skinning = mesh->skinning_weight_count == 0 ? nullptr : mesh->skinning_weights.data();

    for (auto* container = mesh->node_container(); container != nullptr;
         container = container->next.get()) {
        auto const triangle_total = container->face_count();
        for (std::int32_t index = 0; index < triangle_total; ++index) {
            auto const* const triangle = container->face(index);
            add_unique_material(materials, triangle->material.get());
        }
        for (auto const& strip : container->strips) {
            add_unique_material(materials, strip.material.get());
        }
    }

    auto step = job->begin_progress_step(2);
    step.set(1, nullptr);
    ASSERT(render_states.empty());
    ASSERT(material_map.empty());
    if (!materials.empty()) {
        auto const flags_for_shaders = *construction_flags;
        auto const bone_limit = bone_count;
        auto material_step = job->begin_progress_step(materials.size());
        render_states.reserve(materials.size() + render_states.size());
        for (std::size_t index = 0; index < materials.size(); ++index) {
            material_step.set(1, nullptr);
            auto* const material_object = materials[index].get();
            ASSERT(material_object != nullptr);
            auto* const material = static_cast<Material*>(material_object);
            JobUsedInScope const used_in_scope(*job, material->source_path());
            auto shader_flags = flags_for_shaders;
            auto shader = create_material_shader(*job, material, model->source_path, nullptr, &shader_flags,
                                                 bone_limit);
            if (shader == nullptr) {
                continue;
            }
            material_map.emplace(IntrusivePointer<RefObject>::retained(material_object), shader);
            auto const known = std::any_of(render_states.begin(), render_states.end(), [&](auto const& state) { return state.get() == shader.get(); });
            if (!known) {
                render_states.push_back(shader);
            }
        }
    }
    step.set(1, nullptr);

    auto affected_by_lights = false;
    auto uses_light_state_bits = false;
    auto uses_blend = false;
    for (auto const& state : render_states) {
        auto const shader_flags = state->setup.flags;
        affected_by_lights = affected_by_lights || !has_flag(shader_flags, ShaderFlag::unlit);
        uses_light_state_bits = uses_light_state_bits || has_flag(shader_flags, ShaderFlag::sorted);
        uses_blend = uses_blend || has_flag(shader_flags, ShaderFlag::deformed);
    }

    batches.resize(render_states.size());
    for (std::size_t index = 0; index < render_states.size(); ++index) {
        batches[index].shader = render_states[index];
    }

    level_of_detail_count = 0;
    if (auto* container = mesh->node_container(); container != nullptr) {
        auto previous_distance = 0.0f;
        for (;;) {
            auto& level = levels_of_detail[level_of_detail_count];
            auto const distance = container->distance;
            if (distance > 1.8262276e19f) {
                level.distance = std::numeric_limits<float>::max();
                previous_distance = 1.8446743e19f;
                level.fade_distance = std::numeric_limits<float>::max();
            } else {
                auto const fade = container->fade;
                level.distance = distance * distance;
                auto const candidate = distance - std::fabs(fade) * (distance - previous_distance);
                auto const lower = distance + -3.0f;
                auto const limited = candidate < lower ? lower : candidate;
                auto const chosen = fade < 0.0f ? candidate : limited;
                level.fade_distance = chosen * chosen;
                previous_distance = distance;
            }
            auto const triangle_total = container->face_count();
            for (std::int32_t index = 0; index < triangle_total; ++index) {
                auto const* const triangle = container->face(index);
                auto const found = material_map.find(triangle->material.get());
                if (found == material_map.end()) {
                    continue;
                }
                auto const state_index = find_render_state(render_states, found->second.get());
                batches[state_index].triangles.push_back({.triangle = triangle, .level = level_of_detail_count});
            }
            for (auto const& strip : container->strips) {
                auto const found = [&] {
                    auto const held = strip.material;
                    return material_map.find(held.get());
                }();
                if (found == material_map.end()) {
                    continue;
                }
                auto const state_index = find_render_state(render_states, found->second.get());
                auto const vertex_total = strip.vertex_count;
                if (vertex_total < 3) {
                    continue;
                }
                auto const triangle_total_in_strip = vertex_total - 2;
                std::int32_t done = 0;
                while (done < triangle_total_in_strip) {
                    auto const remaining = triangle_total_in_strip - done;
                    auto const chunk = remaining > STRIP_CHUNK_LIMIT ? STRIP_CHUNK_SIZE : remaining;
                    batches[state_index].strips.push_back({.strip = strip.copy_range(done, chunk), .level = level_of_detail_count});
                    done += chunk;
                }
            }
            container = container->next.get();
            level_of_detail_count = static_cast<std::uint8_t>(level_of_detail_count + 1);
            if (container == nullptr || level_of_detail_count >= MAXIMUM_LEVELS) {
                break;
            }
        }
    }

    material_map.clear();
    materials.clear();
    materials.shrink_to_fit();
    render_states.clear();
    render_states.shrink_to_fit();

    auto const split_count = batches.size();
    for (std::size_t index = 0; index < split_count; ++index) {
        while (batches[index].triangles.size() > MAXIMUM_TRIANGLES_PER_BATCH) {
            auto const size = batches[index].triangles.size();
            log_model_loader_message(&model_loader, "Found more than %d faces per material: %d",
                                     static_cast<std::uint64_t>(MAXIMUM_TRIANGLES_PER_BATCH), static_cast<std::uint64_t>(size));
            batches.emplace_back();
            auto& batch = batches[index];
            auto& added = batches.back();
            added.shader = batch.shader;
            auto const moved_count = std::min(size - MAXIMUM_TRIANGLES_PER_BATCH, MAXIMUM_TRIANGLES_PER_BATCH);
            auto const first = batch.triangles.begin() + static_cast<std::ptrdiff_t>(MAXIMUM_TRIANGLES_PER_BATCH);
            auto const last = first + static_cast<std::ptrdiff_t>(moved_count);
            added.triangles.insert(added.triangles.end(), first, last);
            batch.triangles.erase(first, last);
            log_model_loader_message(&model_loader, "Created additional list with %d faces", static_cast<std::uint64_t>(moved_count));
        }
    }

    for (std::size_t index = 0; index < batches.size(); ++index) {
        if (batches[index].strips.empty()) {
            continue;
        }
        auto triangle_total = static_cast<std::uint64_t>(batches[index].triangles.size());
        for (auto remaining = batches[index].strips.size(); remaining != 0; --remaining) {
            auto const vertex_count = batches[index].strips[remaining - 1].strip->vertex_count;
            if (vertex_count < 3) {
                continue;
            }
            auto const strip_triangles = static_cast<std::uint64_t>(static_cast<std::uint32_t>(vertex_count - 2));
            if (triangle_total + strip_triangles < MAXIMUM_TRIANGLES_PER_BATCH + 1) {
                triangle_total += strip_triangles;
                continue;
            }
            auto entry = std::move(batches[index].strips[remaining - 1]);
            auto target = batches.size();
            for (auto candidate = index + 1; candidate < batches.size(); ++candidate) {
                if (batches[candidate].shader.get() == batches[index].shader.get()) {
                    target = candidate;
                    break;
                }
            }
            if (target != batches.size()) {
                batches[target].strips.push_back(std::move(entry));
            } else {
                batches.emplace_back();
                batches.back().shader = batches[index].shader;
                batches.back().strips.push_back(std::move(entry));
            }
            auto& strips = batches[index].strips;
            strips.erase(strips.begin() + static_cast<std::ptrdiff_t>(remaining - 1));
        }
    }

    if (has_flag(flags, GameObjectFlag::has_parts)) {
        for (std::size_t index = 0; index < batches.size(); ++index) {
            if (!batches[index].strips.empty()) {
                throw std::runtime_error("Skinning with tristrips not implemented yet");
            }
            auto const bone_limit = static_cast<std::int64_t>(static_cast<std::uint32_t>(bone_count));
            auto& batch = batches[index];
            batch.bone_table.clear();
            batch.bone_count = 0;
            if (static_cast<std::int32_t>(bone_total) != 0) {
                batch.bone_table.resize(static_cast<std::size_t>(bone_total), -1);
            }
            std::int32_t running = batch.bone_count;
            std::size_t faces_done = 0;
            auto overflow = false;
            auto const face_total = batch.triangles.size();
            for (; faces_done < face_total && !overflow; ++faces_done) {
                auto const* const triangle = batch.triangles[faces_done].triangle;
                auto face_running = running;
                for (std::size_t corner = 0; corner < 3 && !overflow; ++corner) {
                    auto const& weights = skinning[triangle->vertices[corner]];
                    for (auto const& influence : weights.influences) {
                        auto const bone = static_cast<std::int64_t>(influence.bone);
                        if (bone == -1) {
                            break;
                        }
                        if (influence.weight <= 0.0f) {
                            break;
                        }
                        ASSERT(static_cast<std::uint32_t>(bone) < static_cast<std::uint32_t>(bone_total));
                        if (batch.bone_table[static_cast<std::size_t>(bone)] != -1) {
                            continue;
                        }
                        if (static_cast<std::int64_t>(face_running) == bone_limit) {
                            overflow = true;
                            break;
                        }
                        batch.bone_table[static_cast<std::size_t>(bone)] = face_running;
                        auto const slot = static_cast<std::int64_t>(batch.bone_count);
                        batch.bones[static_cast<std::size_t>(slot)] = bone;
                        face_running = static_cast<std::int32_t>(slot + 1);
                        batch.bone_count = face_running;
                    }
                }
                if (overflow) {
                    batch.bone_count = running;
                    break;
                }
                running = face_running;
            }
            log_verbose("Assigned %d bones to %d faces\n", static_cast<std::int64_t>(running), static_cast<std::uint64_t>(faces_done));
            if (faces_done >= batches[index].triangles.size()) {
                continue;
            }
            batches.emplace_back();
            auto& source = batches[index];
            auto& added = batches.back();
            added.shader = source.shader;
            auto const first = source.triangles.begin() + static_cast<std::ptrdiff_t>(faces_done);
            if (source.triangles.end() - first >= 1) {
                added.triangles.insert(added.triangles.end(), first, source.triangles.end());
            }
            source.triangles.erase(first, source.triangles.end());
        }
    }

    if (!batches.empty()) {
        Matrix4x3rm<float> normal_matrix;
        auto* const normal_transform = transform == nullptr ? nullptr : &normal_matrix;
        for (auto& batch : batches) {
            local_indices.clear();
            vertex_list.clear();
            vertex_remap.clear();
            auto const shader = batch.shader;
            ASSERT(shader != nullptr);
            auto remap_vertex = [&](std::int32_t source) {
                auto const found = vertex_remap.find(source);
                if (found != vertex_remap.end()) {
                    return found->second;
                }
                auto const created = static_cast<std::uint16_t>(vertex_list.size());
                vertex_list.push_back(source);
                vertex_remap.emplace(source, created);
                return created;
            };
            if (has_flag(initial_flags, ShaderFlag::merge_vertices) && !batch.triangles.empty()) {
                std::int32_t largest = -1;
                auto prefill = true;
                for (auto const& entry : batch.triangles) {
                    auto const& vertices = entry.triangle->vertices;
                    if (vertices[0] > LARGEST_PREFILL_VERTEX || vertices[1] > LARGEST_PREFILL_VERTEX || vertices[2] > LARGEST_PREFILL_VERTEX) {
                        prefill = false;
                        break;
                    }
                    largest = std::max(largest, vertices[0]);
                    largest = std::max(largest, vertices[1]);
                    largest = std::max(largest, vertices[2]);
                }
                if (prefill && largest >= 0) {
                    for (std::int32_t vertex = 0;; ++vertex) {
                        auto const created = static_cast<std::uint16_t>(vertex_list.size());
                        vertex_list.push_back(vertex);
                        vertex_remap.emplace(vertex, created);
                        if (vertex == largest) {
                            break;
                        }
                    }
                }
            }
            std::int32_t total_indices = 0;
            for (auto const& entry : batch.triangles) {
                total_indices += 3;
                for (std::size_t corner = 0; corner < 3; ++corner) {
                    local_indices.push_back(remap_vertex(entry.triangle->vertices[corner]));
                }
            }
            for (auto const& entry : batch.strips) {
                auto* const strip = entry.strip.get();
                auto const count = strip->vertex_count;
                for (std::int32_t position = 0; position < count; ++position) {
                    strip->vertices.data()[position] = remap_vertex(strip->vertices.data()[position]);
                }
                total_indices += count;
            }
            auto const vertex_total = vertex_list.size();

            std::shared_ptr<VertexBuffer> vertex_buffer;
            if (has_flag(*construction_flags, ShaderFlag::shader_vertex_buffer)) {
                vertex_buffer = shader->create_vertex_buffer();
            } else {
                std::shared_ptr<Shader> const shader_argument = shader;
                vertex_buffer = create_pooled_vertex_buffer(shader_argument, static_cast<std::uint16_t>(vertex_total), 0);
            }
            ASSERT(vertex_buffer != nullptr);
            ScopedRendererContext const renderer_context;
            std::int32_t first_vertex = 0;
            auto writer = vertex_buffer->allocate_vertices(renderer_context.context, static_cast<std::int32_t>(vertex_total), &first_vertex);
            std::vector<std::int32_t> const* bone_argument = nullptr;
            if (has_flag(flags, GameObjectFlag::has_parts)) {
                bone_argument = &batch.bone_table;
            }
            if (transform != nullptr) {
                transform->normal_matrix_into(normal_matrix);
            }
            {
                VertexConversionScratch scratch;
                if (static_cast<std::int32_t>(vertex_total) >= 1) {
                    for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(vertex_total); ++index) {
                        shader->setup.vertex_elements.write_vertex_attributes(mesh, &scratch, &writer,
                                                vertex_list[index], static_cast<std::int32_t>(index) + first_vertex, transform, normal_transform,
                                                bone_argument, static_cast<std::size_t>(static_cast<std::uint32_t>(bone_count)));
                    }
                }
            }
            vertex_buffer->commit_vertices(renderer_context.context, &writer);

            auto index_buffer = create_pooled_index_buffer(shader, total_indices, 0);
            ASSERT(index_buffer != nullptr);
            index_buffer->lock();
            auto const first_index = index_buffer->allocate_indices(total_indices);
            auto running_index = first_index;
            auto const vertex_offset = static_cast<std::uint16_t>(first_vertex);
            for (std::size_t level = 0; level < MAXIMUM_LEVELS; ++level) {
                RenderObjectListNode* node = nullptr;
                auto create_node = [&] {
                    return &level_lists[level].emplace_front(vertex_buffer, shader.get());
                };
                std::int32_t triangle_indices_written = 0;
                std::int32_t range_first = 0;
                if (!batch.triangles.empty()) {
                    for (std::size_t face = 0; face < batch.triangles.size(); ++face) {
                        if (batch.triangles[face].level != level) {
                            continue;
                        }
                        if (node == nullptr) {
                            node = create_node();
                            range_first = running_index;
                        }
                        auto* const destination = index_buffer->indices.data() + running_index;
                        for (std::size_t corner = 0; corner < 3; ++corner) {
                            destination[corner] = static_cast<std::uint16_t>(local_indices[face * 3 + corner] + vertex_offset);
                        }
                        running_index += 3;
                        triangle_indices_written += 3;
                    }
                    if (triangle_indices_written > 0) {
                        node->set_triangle_range(index_buffer.get(), range_first, triangle_indices_written);
                        if (has_flag(flags, GameObjectFlag::has_parts)) {
                            node->assign_bone_table(batch.bone_table);
                        }
                    }
                }
                for (auto const& entry : batch.strips) {
                    if (entry.level != level) {
                        continue;
                    }
                    if (node == nullptr) {
                        node = create_node();
                    }
                    auto const count = entry.strip->vertex_count;
                    auto next_index = running_index;
                    if (count >= 1) {
                        auto* const destination = index_buffer->indices.data() + running_index;
                        for (std::int32_t position = 0; position < count; ++position) {
                            destination[position] = static_cast<std::uint16_t>(entry.strip->vertices.data()[position] + first_vertex);
                        }
                        next_index = running_index + count;
                    }
                    node->set_strip_range(index_buffer.get(), running_index, count);
                    node = nullptr;
                    running_index = next_index;
                }
            }
            index_buffer->unlock();

            auto buffer_node = std::make_unique<RenderObjectBufferNode>(vertex_buffer, first_vertex, static_cast<std::int32_t>(vertex_total), index_buffer,
                                                                        first_index, total_indices);
            buffer_node->next = std::move(buffer_nodes);
            buffer_nodes = std::move(buffer_node);
        }
        batches.clear();
    }

    level_of_detail_limit = level_of_detail_count;
    if (level_of_detail_count == 0) {
        ASSERT(level_lists[0].empty());
    } else if (levels_of_detail[level_of_detail_count - 1].distance >= std::numeric_limits<float>::max()) {
        level_of_detail_limit = static_cast<std::uint8_t>(level_of_detail_count - 1);
    }
    set_affected_by_lights(affected_by_lights);
    set_uses_light_state_bits(uses_light_state_bits);
    flags = with_flag(flags, GameObjectFlag::uses_blend, uses_blend);
}

namespace {
constexpr std::int32_t MAXIMUM_BONE_COUNT = 0x40;

struct HeldChildren {
    std::vector<IntrusivePointer<RefObject>> children;
};

struct HeldResources {
    std::vector<std::shared_ptr<void>> resources;
};
}

bool RenderObject::construct_from_mesh(JobState* job, ShaderFlag* construction_flags, Model* model, MeshBase* mesh,
                                       Matrix4x3rm<float> const* transform) {
    if (mesh->get_vertex_count() == 0) {
        return false;
    }
    auto* const container = mesh->node_container();
    if (static_cast<std::int32_t>(container->triangle_count()) == 0) {
        return false;
    }
    auto const held_model = IntrusivePointer<Model>::retained(model);
    auto const held_mesh = IntrusivePointer<MeshBase>::retained(mesh);
    HeldChildren held_children;
    for (auto* child = first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        held_children.children.emplace_back(IntrusivePointer<RefObject>::retained(child));
    }
    while (first_child != nullptr) {
        remove_child(first_child.get());
    }
    HeldResources held_resources;
    for (auto const& list : level_lists) {
        for (auto const& node : list) {
            if (node.entry != nullptr) {
                held_resources.resources.emplace_back(node.entry->shader);
            }
        }
    }
    reset_level_lists();
    if (transform != nullptr) {
        set_world(*transform, false);
    } else {
        set_world(Matrix4x3rm<float>::identity(), true);
    }
    bool has_bones = false;
    std::int32_t bones = 0;
    if (mesh->part_count >= 1 && !mesh->parts.empty() && mesh->skinning_weight_count != 0 && !mesh->skinning_weights.empty()) {
        *construction_flags |= ShaderFlag::skinned;
        bones = mesh->part_count < MAXIMUM_BONE_COUNT ? mesh->part_count : MAXIMUM_BONE_COUNT;
        has_bones = true;
    }
    bone_count = bones;
    set_has_parts(has_bones);
    mesh->bounds(*job, model->source_path);
    pump_job_progress(job, false);
    OrientedBoundingBox box;
    mesh->compute_bounding_box(&box, transform);
    flags = (flags & ~bounds_state_flags) | GameObjectFlag::renderable | GameObjectFlag::world_changed;
    local_bounding_box = box;
    update_hierarchy(true, false, 0);
    auto const built_flags = *construction_flags;
    build_levels(job, &built_flags, model, mesh, transform);
    set_mesh(mesh);
    return true;
}

bool RenderObject::draw_debug_bounds(ViewState const* view, std::int32_t plane_mask, DebugDrawFlag const* mode, DynamicDraw* draw) {
    if (!has_flag(*mode, DebugDrawFlag::object_bounds)) {
        return false;
    }
    return GameObject::draw_debug_bounds(view, plane_mask, mode, draw);
}

bool RenderObject::construct_from_model(JobState* job, ShaderFlag* shader_flags, std::int32_t const* mirrored, Model* model,
                                        Matrix4x3rm<float> const* parent_transform) {
    GameObject* const game_object = this;
    auto const mirrored_value = *mirrored;
    *shader_flags |= ShaderFlag::static_object;
    std::vector<IntrusivePointer<RefObject>> previous_children;
    for (auto* child = game_object->first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        IntrusivePointer<RefObject> reference = IntrusivePointer<RefObject>::retained(child);
        previous_children.push_back(std::move(reference));
    }
    while (game_object->first_child != nullptr) {
        game_object->remove_child(game_object->first_child.get());
    }
    NodeCache cache;
    auto const mesh_count = static_cast<std::int32_t>(model->mesh_count());
    if (mesh_count < 1) {
        return false;
    }
    auto step = job->begin_progress_step(static_cast<std::uint32_t>(mesh_count));
    auto const without_node_transform = (mirrored_value & 1) != 0;
    if (mesh_count == 1) {
        step.set(1, nullptr);
        auto const mesh = model->mesh_reference(0);
        Matrix4x3rm<float> transform;
        compute_mesh_world_transform(without_node_transform, model, mesh.get(), &cache, parent_transform, &transform);
        auto construction_flags = *shader_flags;
        auto const built = construct_from_mesh(job, &construction_flags, model, mesh.get(), transform.is_identity() ? nullptr : &transform);
        return built;
    }
    reset_level_lists();
    bool added = false;
    for (std::int32_t index = 0; index != mesh_count; ++index) {
        step.set(1, nullptr);
        auto const mesh = model->mesh_reference(index);
        auto* const memory = new RenderObject(GameObjectFlag::child_object);
        IntrusivePointer<RefObject> child(memory);
        Matrix4x3rm<float> transform;
        compute_mesh_world_transform(without_node_transform, model, mesh.get(), &cache, parent_transform, &transform);
        auto construction_flags = *shader_flags;
        if (memory->construct_from_mesh(job, &construction_flags, model, mesh.get(),
                                                                         transform.is_identity() ? nullptr : &transform)) {
            game_object->add_child(memory);
            added = true;
        }
    }
    game_object->update_hierarchy(true, false, 0);
    return added;
}
}
