#include "nolimits/background_generator.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/face_list.hpp"
#include "engine/file_path.hpp"
#include "engine/intersection.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/noise.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/pseudo_number_generator_mt19937.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/system.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/background.hpp"
#include "nolimits/background_height_grid.hpp"
#include "nolimits/background_layer_texture_rows.hpp"
#include "nolimits/background_models.hpp"
#include "nolimits/background_plant_distance_order.hpp"
#include "nolimits/background_plant_layer.hpp"
#include "nolimits/background_plant_placement.hpp"
#include "nolimits/background_plant_placer.hpp"
#include "nolimits/background_plant_slot.hpp"
#include "nolimits/background_recreation.hpp"
#include "nolimits/background_texture_layer.hpp"
#include "nolimits/ground_vertex_generator.hpp"
#include "nolimits/park_destruction.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/warning_flag_scope.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <limits>
#include <math.h>
#include <memory>
#include <new>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

namespace {

constexpr float DEFAULT_BLEND_RADIUS = 12000.0f;
constexpr std::array<float, 2> DEFAULT_BASE_HEIGHTS = {1.0f, 1500.0f};
constexpr std::array<std::int32_t, 2> DEFAULT_DETAIL_RESOLUTIONS = {32, 360};
constexpr std::int32_t DEFAULT_SAMPLE_COUNT = 50000;

}

void BackgroundGenerator::release_ground() {
    ground_object.reset();
    ground_alpha = {};
    ground_alpha_resolution = 0;
}

BackgroundGenerator::BackgroundGenerator(Terrain* terrain) : terrain(terrain) {
    auto const processors = static_cast<std::int32_t>(engine::System::processor_information(engine::ProcessorInformation::logical_processor_count));
    auto const cores = static_cast<std::int32_t>(engine::System::processor_information(engine::ProcessorInformation::physical_processor_count));
    auto const reduced_by_one = (processors > 2 ? processors : 2) - 1;
    auto const reduced_by_two = (processors > 3 ? processors : 3) - 2;
    worker_count = processors < cores * 2 ? reduced_by_one : reduced_by_two;
    dispatches_with_priority = engine::default_dispatches_with_priority;
    reset();
}

void BackgroundGenerator::reset() {
    inverse_height_range = 1.0f;
    octave_count = 0;
    base_heights = DEFAULT_BASE_HEIGHTS;
    blend_half_size = 1020.0f;
    blend_radius = DEFAULT_BLEND_RADIUS;
    blend_threshold = DEFAULT_BLEND_RADIUS;
    blends_with_terrain = true;
    ground_heights[1] = 1.0f;
    perlin_size = 5000.0f;
    inverse_perlin_size = 0.0002f;
    minimum_height = 0.0f;
    maximum_height = 0.0f;
    perlin_offsets = {0.0f, 0.0f};
    perlin_persistence = 0.35f;
    ground_heights[0] = 1.0f;
    blend_tangents = {0.0f, 0.0f};
    detail_blend = 0.25f;
    detail_resolutions = DEFAULT_DETAIL_RESOLUTIONS;
    texture_resolution = 1024;
    sample_count = DEFAULT_SAMPLE_COUNT;
    background_layers.clear();
    background_layers.emplace_back(EnvironmentBackgroundLayer{});
    height_samples.clear();
    rivers.clear();
    environment_rivers.clear();
    ground_object.reset();
    for (std::size_t index = 0; index < 3; ++index) {
        plant(index).reset();
        plant_intensities[index] = 0.0f;
    }
    ground_alpha.clear();
    ground_alpha_resolution = 0;
}

bool BackgroundGenerator::terrain_height_at(engine::Vector3<float>* position) {
    if (ground_object == nullptr) {
        return false;
    }
    auto const top = base_heights[1] + 1.0f;
    float maximum_distance = top - base_heights[0];
    engine::Vector3<float> const origin = {.x = position->x, .y = top, .z = position->z};
    engine::Vector3<float> const direction = {.x = 0.0f, .y = -1.0f, .z = 0.0f};
    engine::SceneQueryMode const trace_flags{};
    engine::Vector3<float> hit_position;
    engine::Plane<float> hit_plane;
    std::int32_t hit_index;
    if (!ground_object->trace_ray_hit(&origin, &direction, &trace_flags, &maximum_distance,
                                      &hit_position, &hit_plane, &hit_index)) {
        return false;
    }
    position->y = hit_position.y;
    return true;
}

float BackgroundGenerator::smooth_step(float ratio) {
    auto const squared = ratio * ratio;
    return squared * (ratio * -2.0f + 3.0f);
}

float BackgroundGenerator::ground_height(float x, float raw_height, float z, bool carves_rivers) const {
    auto const below_maximum = maximum_height > raw_height ? raw_height : maximum_height;
    auto const clamped = minimum_height < raw_height ? below_maximum : minimum_height;
    auto const fraction = inverse_height_range * (clamped - minimum_height);
    auto height = base_heights[0] * (1 - fraction) + base_heights[1] * fraction;
    if (blends_with_terrain) {
        auto const half_size = blend_half_size;
        auto const radius = blend_radius;
        auto blend = engine::unit_clamped(background_blend_factor(half_size, radius, x, z));
        auto const threshold = blend_threshold;
        if (half_size < threshold && threshold < radius) {
            auto const blended_distance = half_size * (1 - blend) + radius * blend;
            if (blended_distance >= threshold) {
                blend = 1;
            } else if (blended_distance <= half_size) {
                blend = 0;
            } else {
                blend = engine::unit_clamped((blended_distance - half_size) / (threshold - half_size));
            }
        }
        auto const edge_height = terrain_edge_height(x, fraction, z);
        auto const terrain_weight = engine::unit_clamped(engine::Spline::interpolate_hermite(blend, 0.0f, 1.0f, blend_tangents[0], blend_tangents[1]));
        height = edge_height * (1 - terrain_weight) + height * terrain_weight;
    }
    if (!carves_rivers) {
        return height;
    }
    return carve_rivers(x, height, z);
}

float BackgroundGenerator::carve_rivers(float x, float height, float z) const {
    engine::Vector3<float> const point = {.x = x, .y = z, .z = 0};
    if (rivers.empty()) {
        return height;
    }
    auto nearest_edge = FLT_MAX;
    auto deepest = FLT_MAX;
    auto depth_factor = 1.0f;
    for (auto const& river : rivers) {
        auto const* const first = river.points.data();
        auto const* const last = river.points.data() + river.points.size();
        if (first == last || first + 1 == last) {
            continue;
        }
        for (auto const* current = first + 1; current != last; ++current) {
            auto const& previous = current[-1];
            engine::Vector3<float> const start = {.x = previous.position.x, .y = previous.position.y, .z = 0};
            engine::Vector3<float> const direction = {.x = current->position.x - previous.position.x, .y = current->position.y - previous.position.y, .z = 0};
            auto parameter = 0.0f;
            auto const squared_distance = engine::squared_distance_to_segment(point, start, direction, parameter);
            auto const width = previous.width * (1 - parameter) + parameter * current->width;
            auto const distance = std::sqrt(squared_distance);
            auto const edge = static_cast<float>(static_cast<double>(width) * -0.5 + static_cast<double>(distance));
            auto const factor = river.depth_factor;
            auto const scaled = factor * edge;
            if (scaled < deepest) {
                deepest = scaled;
                depth_factor = factor;
            }
            if (nearest_edge > edge) {
                nearest_edge = edge;
            }
        }
    }
    if (!(deepest < height)) {
        return height;
    }
    if (deepest <= 0) {
        return deepest;
    }
    if (height < 0x1p-22f || std::isnan(height)) {
        return height;
    }
    if (nearest_edge == FLT_MAX) {
        return height;
    }
    auto const smooth = smooth_step(engine::unit_clamped(depth_factor * (nearest_edge / height)));
    return deepest * (1 - smooth) + smooth * height;
}

void BackgroundGenerator::set_perlin_size(float size) {
    perlin_size = size;
    auto const inverse = 1.0f / size;
    inverse_perlin_size = std::fabs(size) >= 0x1p-22f ? inverse : 0.0f;
}

void BackgroundGenerator::apply_environment(Environment const& environment, Settings const& settings) {
    constexpr std::array<std::int32_t, 3> TEXTURE_RESOLUTIONS = {512, 512, 1024};
    constexpr auto GENERATED_BLEND_RADIUS = 12000.0f;
    blends_with_terrain = true;
    ground_heights = {1.0f, 1.0f};
    blend_radius = GENERATED_BLEND_RADIUS;
    blend_half_size = 768.0f - 2.0f;
    blend_threshold = GENERATED_BLEND_RADIUS;
    base_heights = {environment.background_min_height, environment.background_max_height};
    blend_tangents = {environment.background_inner_fade_slope, environment.background_outer_fade_slope};
    set_perlin_size(environment.background_perlin_size);
    perlin_persistence = environment.background_perlin_persistence;
    perlin_offsets = {environment.background_perlin_offset_x, environment.background_perlin_offset_z};
    auto const texture_index = static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int8_t>(settings.texture_resolution)));
    texture_resolution = texture_index < TEXTURE_RESOLUTIONS.size() ? TEXTURE_RESOLUTIONS[texture_index] : 0x800;
    auto const weight = std::pow(engine::unit_clamped(perlin_persistence), 3.0f);
    auto const complement = 1.0f - weight;
    auto const high_detail = complement * 0.4f + weight * 0.9f;
    auto const medium_detail = complement * 0.3f + weight * 0.8f;
    auto const low_detail = complement * 0.2f + weight * 0.7f;
    auto const quality = settings.background_quality;
    detail_blend = low_detail;
    sample_count = 15000;
    if (quality != BackgroundQuality::low) {
        detail_blend = medium_detail;
        sample_count = 27000;
    }
    if (quality == BackgroundQuality::high) {
        detail_blend = high_detail;
        sample_count = 50000;
    }
    detail_resolutions = {96, 512};
    for (auto const& river : environment.rivers) {
        if (river.is_valid()) {
            environment_rivers.push_back(river);
        }
    }
}

namespace {
constexpr std::size_t PLANT_SLOT_COUNT = 3;

constexpr std::int32_t BILLBOARD_CHUNK = 0x10;

constexpr auto MAXIMUM_RADIUS = 4600.0f;
}

void BackgroundGenerator::generate_trees(engine::JobState* job, engine::Model* target) {
    auto const sample_count = static_cast<std::int64_t>(this->sample_count);
    std::array<BackgroundPlantLayer, PLANT_SLOT_COUNT> layers;
    std::int32_t layer_count = 0;
    auto total_weight = 0.0f;
    for (std::size_t slot_index = 0; slot_index != PLANT_SLOT_COUNT; ++slot_index) {
        auto& slot = plant(slot_index);
        auto const intensity = plant_intensities[slot_index];
        if (slot.texture.text.empty() || !(slot.width > 0.0f) || !(slot.height > 0.0f) || !(intensity > 0.0f)) {
            continue;
        }
        auto& layer = layers[static_cast<std::size_t>(layer_count)];
        layer.slot.description = slot.description;
        layer.slot.preview = slot.preview;
        layer.slot.texture = slot.texture;
        layer.slot.height = slot.height;
        layer.slot.width = slot.width;
        layer.slot.trunk_sink = slot.trunk_sink;
        layer.slot.allow_triangles = slot.allow_triangles;
        layer.slot.allow_mirror = slot.allow_mirror;
        layer.weight = intensity < 1.0f ? intensity : 1.0f;
        total_weight = total_weight + layer.weight;
        ++layer_count;
    }
    if (layer_count == 0) {
        return;
    }
    if (total_weight > 1.0f) {
        for (std::int32_t index = 0; index != layer_count; ++index) {
            layers[static_cast<std::size_t>(index)].weight = layers[static_cast<std::size_t>(index)].weight / total_weight;
        }
    }
    auto range_start = 0.0f;
    for (std::int32_t index = 0; index != layer_count; ++index) {
        auto& layer = layers[static_cast<std::size_t>(index)];
        layer.range_begin = range_start;
        range_start = range_start + layer.weight;
        layer.range_end = range_start;
    }
    auto const half_size = blend_half_size;
    auto const blend_radius = this->blend_radius;
    auto const limit_radius = blend_radius < MAXIMUM_RADIUS ? blend_radius : MAXIMUM_RADIUS;
    auto const inner_radius = half_size + 5.0f;
    if (limit_radius - inner_radius < 0x1p-22f) {
        return;
    }
    if (ground_object == nullptr) {
        return;
    }
    engine::PseudoNumberGeneratorMT19937 random_state(0x1571);
    auto const billboard_reach = static_cast<double>(half_size) * 1.41 + 100.0;
    auto const billboard_distance_squared = static_cast<float>(billboard_reach * billboard_reach);
    std::array<float, 2> fade_distances;
    for (std::size_t index = 0; index != fade_distances.size(); ++index) {
        auto const faded = limit_radius + std::array{-800.0f, -3500.0f}[index];
        fade_distances[index] = inner_radius > faded ? inner_radius : faded;
    }
    for (std::int32_t index = 0; index != layer_count; ++index) {
        layers[static_cast<std::size_t>(index)].create_material();
    }
    auto* const created_model = new engine::Model();
    engine::IntrusivePointer<engine::Model> plants{created_model};
    for (std::int32_t index = 0; index != layer_count; ++index) {
        plants->add_material(layers[static_cast<std::size_t>(index)].material.get(), true);
    }
    std::vector<BackgroundPlantPlacement> placements;
    if (static_cast<std::int32_t>(sample_count) != 0) {
        placements.reserve(static_cast<std::size_t>(sample_count));
    }
    engine::ParallelOptions const options = {.thread_count = worker_count};
    BackgroundPlantPlacer const placer = {.generator_state = &random_state,
                                          .placements = &placements,
                                          .layers = layers.data(),
                                          .limit_radius = limit_radius,
                                          .inner_radius = inner_radius,
                                          .generator = this,
                                          .inverse_diameter = 1.0f / (blend_radius + blend_radius),
                                          .layer_count = layer_count,
                                          .fade_distances = fade_distances,
                                          .billboard_distance_squared = billboard_distance_squared};
    engine::ParallelRangeBody const body = [placer](std::int32_t first, std::int32_t last) { placer.place(first, last); };
    options.parallel_for_chunked(0, static_cast<std::int32_t>(sample_count), BILLBOARD_CHUNK, body);
    std::sort(placements.begin(), placements.end(), BackgroundPlantDistanceOrder{});
    {
        auto step = job->begin_progress_step(placements.size());
        for (auto const& placement : placements) {
            step.set(1, nullptr);
            engine::Model* models[] = {plants.get()};
            placement.add_background_plant(1, models, layers[static_cast<std::size_t>(placement.layer_index)].material.get());
        }
    }
    if (static_cast<std::int32_t>(plants->mesh_count()) >= 1) {
        plants->merge_meshes();
        target->append_model(plants.get());
    }
    target->merge_meshes();
}

namespace {
constexpr auto MINIMUM_RANGE = 0x1p-22f;

constexpr auto WATER_DEPTH_LIMIT = -2.0f;
}

float BackgroundGenerator::fractal_noise(float x, float y) const {
    if (octave_count < 1) {
        return 0.0f;
    }
    std::array<float, 2> coordinate = {(perlin_offsets[0] + x) * inverse_perlin_size, (perlin_offsets[1] + y) * inverse_perlin_size};
    double sum = 0.0;
    for (std::int32_t octave = 0; octave != octave_count; ++octave) {
        auto const value = engine::perlin_noise(coordinate[0], coordinate[1]);
        sum = static_cast<double>(value) * octave_amplitudes[static_cast<std::size_t>(octave)] + sum;
        coordinate = {coordinate[0] + coordinate[0], coordinate[1] + coordinate[1]};
    }
    return static_cast<float>(sum);
}

void BackgroundGenerator::generate_ground(engine::StandardMesh* mesh) {
    inverse_height_range = 1.0f;
    maximum_height = 0.0f;
    minimum_height = 0.0f;
    auto const vertex_count = mesh->get_vertex_count();
    auto lowest = std::numeric_limits<float>::max();
    auto highest = -FLT_MAX;
    for (std::int64_t index = 0; index < vertex_count; ++index) {
        auto& vertex = mesh->vertices[index];
        if (vertex.position.x == 0.0f && vertex.position.z == 0.0f) {
            continue;
        }
        auto const height = fractal_noise(vertex.position.x, vertex.position.z);
        vertex.position.y = height;
        highest = height > highest ? height : highest;
        if (height < lowest) {
            lowest = height;
        }
    }
    auto const range = std::fabs(highest - lowest);
    auto const inverse = 1.0f / range;
    inverse_height_range = range < MINIMUM_RANGE || std::isnan(range) ? range : inverse;
    minimum_height = lowest;
    maximum_height = highest;
    engine::ParallelOptions const options = {.thread_count = worker_count, .priority = engine::parallel_priority()};
    GroundVertexGenerator const task = {.mesh = mesh, .generator = this};
    engine::ParallelRangeBody const body = [task](std::int32_t first, std::int32_t last) { task.generate_vertices(first, last); };
    if (dispatches_with_priority) {
        auto const chunk = options.chunk_size(vertex_count);
        options.parallel_for_chunked(0, vertex_count, chunk, body);
    } else {
        options.parallel_for(0, vertex_count, body);
    }
}

void BackgroundGenerator::compute_background_vertex_normals(engine::StandardMesh* mesh) {
    auto const vertex_count = mesh->get_vertex_count();
    for (std::int64_t index = 0; index < vertex_count; ++index) {
        auto& normal = mesh->vertices[index].normal;
        normal.x = 0.0f;
        normal.y = 0.0f;
        normal.z = 0.0f;
    }
    auto* const container = mesh->node_container();
    auto const triangle_count = container->face_count();
    for (std::int32_t index = 0; index < triangle_count; ++index) {
        auto const* const triangle = container->face(index);
        auto& first = mesh->vertices[triangle->vertices[0]];
        auto& second = mesh->vertices[triangle->vertices[1]];
        auto& third = mesh->vertices[triangle->vertices[2]];
        engine::Vector3<float> const first_edge = {.x = second.position.x - third.position.x,
                                                 .y = second.position.y - third.position.y,
                                                 .z = second.position.z - third.position.z};
        engine::Vector3<float> const second_edge = {.x = second.position.x - first.position.x,
                                                  .y = second.position.y - first.position.y,
                                                  .z = second.position.z - first.position.z};
        engine::Vector3<float> face_normal;
        engine::cross_dispatched(first_edge, second_edge, face_normal);
        first.normal.x = face_normal.x + first.normal.x;
        first.normal.y = face_normal.y + first.normal.y;
        first.normal.z = face_normal.z + first.normal.z;
        second.normal.x = face_normal.x + second.normal.x;
        second.normal.y = face_normal.y + second.normal.y;
        second.normal.z = face_normal.z + second.normal.z;
        third.normal.x = face_normal.x + third.normal.x;
        third.normal.y = face_normal.y + third.normal.y;
        third.normal.z = face_normal.z + third.normal.z;
    }
    auto const normalized_count = mesh->get_vertex_count();
    for (std::int64_t index = 0; index < normalized_count; ++index) {
        auto& normal = mesh->vertices[index].normal;
        auto const squared = normal.z * normal.z + (normal.x * normal.x + normal.y * normal.y);
        auto const length = std::sqrt(squared);
        if (length < MINIMUM_RANGE) {
            normal.x = 0.0f;
            normal.y = 1.0f;
            normal.z = 0.0f;
            continue;
        }
        auto const inverse = 1.0f / length;
        normal.x = normal.x * inverse;
        normal.y = normal.y * inverse;
        normal.z = normal.z * inverse;
        if (length == 0.0f) {
            normal.x = 0.0f;
            normal.y = 1.0f;
            normal.z = 0.0f;
        }
    }
}

void BackgroundGenerator::remove_background_triangles_below_water(engine::StandardMesh* mesh, bool* found_below_water) {
    *found_below_water = false;
    auto const vertex_count = mesh->get_vertex_count();
    for (std::int64_t index = 0; index < vertex_count; ++index) {
        auto const& position = mesh->vertices[index].position;
        if (position.x == 0.0f && position.z == 0.0f) {
            continue;
        }
        if (position.y < 0.0f) {
            *found_below_water = true;
            break;
        }
    }
    engine::log_verbose("Has vertices below water: %d\n", static_cast<std::int32_t>(*found_below_water));
    if (*found_below_water) {
        auto* const first_container = mesh->node_container();
        auto const triangle_count = first_container->face_count();
        std::int32_t kept = 0;
        for (std::int32_t index = 0; index < triangle_count; ++index) {
            auto* const container = mesh->node_container();
            auto* const triangle = container->face(index);
            auto const& vertices = mesh->vertices;
            auto const above_water = vertices[triangle->vertices[0]].position.y > WATER_DEPTH_LIMIT ||
                                     vertices[triangle->vertices[1]].position.y > WATER_DEPTH_LIMIT ||
                                     vertices[triangle->vertices[2]].position.y > WATER_DEPTH_LIMIT;
            if (!above_water) {
                continue;
            }
            if (index != kept) {
                auto* const kept_container = mesh->node_container();
                auto* const destination = kept_container->face(kept);
                *destination = *triangle;
            }
            ++kept;
        }
        if (kept != triangle_count) {
            mesh->resize_node_entries(kept, true);
        }
    }
    mesh->remove_unreferenced_vertices();
}

namespace {
constexpr std::int32_t GRID_SIZE = 0x200;

constexpr auto GRID_LAST_INDEX = 511.0f;

constexpr auto GRID_LAST_INDEX_WIDE = 511.0;

constexpr auto GRID_CENTER_WIDE = 256.0;

constexpr auto DEGREES_FULL_TURN = 360.0f;

constexpr auto DEGREES_SECOND_DIAGONAL = 135.0f;

constexpr auto DEGREES_THIRD_DIAGONAL = 225.0f;

constexpr auto DEGREES_HALF_TURN = 180.0f;

struct PathDirection {
    std::int8_t id = 1;
    std::int8_t dx = 0;
    std::int8_t dy = -1;
};

constexpr std::array<PathDirection, 8> DIRECTIONS_BY_ID = {{
    {1, 0, -1},
    {2, 1, -1},
    {3, 1, 0},
    {4, 1, 1},
    {5, 0, 1},
    {6, -1, 1},
    {7, -1, 0},
    {8, -1, -1},
}};

bool is_known_direction(std::int32_t id) {
    return static_cast<std::uint32_t>(id - 1) <= 7;
}

PathDirection const& direction_after(std::int32_t id) {
    if (!is_known_direction(id)) {
        return DIRECTIONS_BY_ID[0];
    }
    return DIRECTIONS_BY_ID[static_cast<std::size_t>(id) % 8];
}

PathDirection const& direction_before(std::int32_t id) {
    if (!is_known_direction(id)) {
        return DIRECTIONS_BY_ID[0];
    }
    return DIRECTIONS_BY_ID[static_cast<std::size_t>(id + 6) % 8];
}

struct PathNode {
    std::int32_t x = 0;
    std::int32_t y = 0;
    float cost = 0;
    std::int32_t steps = 0;
    PathNode* parent = nullptr;
    PathDirection direction;
    std::int32_t straight_run = 1;
    float heuristic = 0;
};

using PathPoints = std::vector<std::pair<std::int32_t, std::int32_t>>;

float distance_between(std::int32_t from_x, std::int32_t from_y, std::int32_t to_x, std::int32_t to_y) {
    auto const horizontal = static_cast<float>(to_x - from_x);
    auto const vertical = static_cast<float>(to_y - from_y);
    auto const vertical_squared = vertical * vertical;
    return std::sqrt(horizontal * horizontal + vertical_squared);
}

bool open_order(PathNode const* first, PathNode const* second) {
    return first->heuristic + first->cost > second->heuristic + second->cost;
}

struct PathFinder {
    HeightGrid* grid;
    std::int32_t maximum_jump;
    std::vector<PathNode> nodes;
    std::set<PathNode*> closed;
    std::vector<PathNode*> open;

    PathFinder(HeightGrid* search_grid, std::int32_t jump_limit) : grid(search_grid), maximum_jump(jump_limit) {
        auto const width = grid->width;
        auto const height = grid->height;
        auto const cell_count = width * height;
        if (cell_count != 0) {
            nodes.resize(static_cast<std::size_t>(cell_count));
        }
        for (std::int32_t x = 0; x < width; ++x) {
            for (std::int32_t y = 0; y < height; ++y) {
                auto& node = nodes[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
                node.x = x;
                node.y = y;
            }
        }
    }

    PathNode* node_at(std::int32_t x, std::int32_t y) {
        return &nodes[static_cast<std::size_t>(static_cast<std::int32_t>(grid->width * y + x))];
    }

    void push_open(PathNode* node) {
        open.push_back(node);
        std::push_heap(open.begin(), open.end(), open_order);
    }

    void pop_open() {
        std::pop_heap(open.begin(), open.end(), open_order);
        open.pop_back();
    }

    void remove_from_open(PathNode* node) {
        auto const position = std::find(open.begin(), open.end(), node);
        if (position == open.end()) {
            return;
        }
        if (position == open.begin()) {
            pop_open();
            return;
        }
        if (position + 1 != open.end()) {
            *position = open.back();
        }
        open.pop_back();
        if (open.size() >= 2) {
            std::make_heap(open.begin(), open.end(), open_order);
        }
    }

    bool is_pending(PathNode* node) {
        if (std::find(open.begin(), open.end(), node) != open.end()) {
            return true;
        }
        return closed.find(node) != closed.end();
    }

    std::unique_ptr<PathPoints> find(std::int32_t start_x, std::int32_t start_y, std::int32_t goal_x, std::int32_t goal_y,
                                     PathDirection start_direction, bool limit_turns) {
        std::unique_ptr<PathPoints> result;
        if (grid->is_blocked(goal_x, goal_y)) {
            return result;
        }
        auto* const start_node = node_at(start_x, start_y);
        auto* const goal_node = node_at(goal_x, goal_y);
        start_node->cost = 0.0f;
        start_node->steps = 0;
        start_node->heuristic = 0.0f;
        start_node->direction = start_direction;
        goal_node->parent = nullptr;
        closed.clear();
        open.clear();
        push_open(start_node);
        while (!open.empty()) {
            auto* const current = open.front();
            if (current == goal_node) {
                break;
            }
            pop_open();
            closed.insert(current);
            auto const& after = direction_after(current->direction.id);
            auto const& two_after = direction_after(after.id);
            std::int32_t candidate_id = static_cast<std::uint8_t>(two_after.id);
            for (std::int32_t index = 0; index < 3; ++index) {
                auto const& candidate = direction_before(static_cast<std::int8_t>(candidate_id));
                candidate_id = static_cast<std::uint8_t>(candidate.id);
                auto const current_x = current->x;
                auto const current_y = current->y;
                if (current_x >= 2 && current_y >= 2 && current_x < grid->width - 2 && current_y < grid->height - 2) {
                    auto const horizontal_remaining = std::abs(current_x - goal_x);
                    auto const vertical_remaining = std::abs(current_y - goal_y);
                    auto const far_from_goal = horizontal_remaining > 1 || vertical_remaining > 1;
                    if (limit_turns && far_from_goal) {
                        auto const run = current->straight_run;
                        if (index == 1) {
                            if (run > 3) {
                                continue;
                            }
                        } else if (run < 2) {
                            continue;
                        }
                    }
                }
                auto const next_x = current_x + candidate.dx;
                auto const next_y = current_y + candidate.dy;
                if ((next_x | next_y) < 0) {
                    continue;
                }
                if (grid->width <= next_x || grid->height <= next_y) {
                    continue;
                }
                if (next_x != start_x || next_y != start_y) {
                    if (grid->is_blocked(next_x, next_y)) {
                        continue;
                    }
                }
                auto* const next_node = node_at(next_x, next_y);
                if (next_node == node_at(start_x, start_y)->parent) {
                    continue;
                }
                if (maximum_jump != -1) {
                    auto const horizontal = std::abs(next_x - goal_x);
                    auto const vertical = std::abs(next_y - goal_y);
                    auto const remaining = std::max(static_cast<std::uint32_t>(horizontal), static_cast<std::uint32_t>(vertical));
                    if (static_cast<std::int32_t>(remaining) > maximum_jump - current->steps) {
                        continue;
                    }
                }
                auto const new_cost = current->cost + grid->step_cost(current->x, current->y, next_x, next_y);
                if (new_cost < next_node->cost) {
                    remove_from_open(next_node);
                    closed.erase(next_node);
                } else if (is_pending(next_node)) {
                    continue;
                }
                next_node->cost = new_cost;
                next_node->heuristic = distance_between(next_x, next_y, goal_x, goal_y);
                next_node->steps = current->steps + 1;
                next_node->parent = current;
                next_node->direction = candidate;
                if (static_cast<std::uint8_t>(candidate.id) == static_cast<std::uint8_t>(current->direction.id)) {
                    next_node->straight_run = current->straight_run + 1;
                } else {
                    next_node->straight_run = 1;
                }
                push_open(next_node);
            }
        }
        if (goal_node->parent == nullptr) {
            return result;
        }
        result = std::make_unique<PathPoints>();
        auto const goal_index = grid->width * goal_y + goal_x;
        auto const start_index = grid->width * start_y + start_x;
        if (goal_index != start_index) {
            auto* node = goal_node;
            do {
                result->insert(result->begin(), {node->x, node->y});
                node = node->parent;
            } while (node != start_node);
        }
        result->insert(result->begin(), {start_x, start_y});
        return result;
    }
};

struct AngleBlend {
    std::array<float, 2> weights;
    PathDirection direction;
};

float unit_weight(float tangent) {
    auto const scaled = static_cast<double>(tangent) * 0.5 + 0.5;
    auto const limited = std::fmin(scaled, 1.0);
    return static_cast<float>(scaled > 0.0 ? limited : 0.0);
}

float tangent_of_degrees(float degrees) {
    return std::tan(engine::radians(degrees));
}

AngleBlend blend_for_angle(float angle) {
    auto const remainder = std::fmod(angle, DEGREES_FULL_TURN);
    auto const degrees = remainder < 0.0f ? remainder + DEGREES_FULL_TURN : remainder;
    AngleBlend blend;
    if (degrees >= 45.0f && degrees <= DEGREES_SECOND_DIAGONAL) {
        blend.weights[0] = 1.0f;
        blend.weights[1] = unit_weight(tangent_of_degrees(degrees + -90.0f));
        if (degrees >= 112.5f) {
            blend.direction = DIRECTIONS_BY_ID[3];
        } else if (degrees <= 67.5f) {
            blend.direction = DIRECTIONS_BY_ID[1];
        } else {
            blend.direction = DIRECTIONS_BY_ID[2];
        }
        return blend;
    }
    if (degrees >= DEGREES_SECOND_DIAGONAL && degrees <= DEGREES_THIRD_DIAGONAL) {
        blend.weights[1] = 1.0f;
        blend.weights[0] = unit_weight(-tangent_of_degrees(degrees + -DEGREES_HALF_TURN));
        if (degrees >= 202.5f) {
            blend.direction = DIRECTIONS_BY_ID[5];
        } else if (degrees <= 157.5f) {
            blend.direction = DIRECTIONS_BY_ID[3];
        } else {
            blend.direction = DIRECTIONS_BY_ID[4];
        }
        return blend;
    }
    if (degrees >= DEGREES_THIRD_DIAGONAL && degrees <= 315.0f) {
        blend.weights[0] = 0.0f;
        blend.weights[1] = unit_weight(-tangent_of_degrees(degrees + -270.0f));
        if (degrees >= 292.5f) {
            blend.direction = DIRECTIONS_BY_ID[7];
        } else if (degrees <= 247.5f) {
            blend.direction = DIRECTIONS_BY_ID[5];
        } else {
            blend.direction = DIRECTIONS_BY_ID[6];
        }
        return blend;
    }
    blend.weights[1] = 0.0f;
    blend.weights[0] = unit_weight(tangent_of_degrees(degrees));
    if (degrees >= 22.5f && degrees < DEGREES_HALF_TURN) {
        blend.direction = DIRECTIONS_BY_ID[1];
    } else if (degrees <= 337.5f && degrees > DEGREES_HALF_TURN) {
        blend.direction = DIRECTIONS_BY_ID[7];
    } else {
        blend.direction = DIRECTIONS_BY_ID[0];
    }
    return blend;
}

float unit_limited(float value) {
    auto const limited = std::fmin(value, 1.0f);
    return value > 0.0f ? limited : 0.0f;
}

std::int32_t saturating_ceiling(double value) {
    if (value != value) {
        return 0;
    }
    if (value >= 2147483648.0) {
        return INT32_MAX;
    }
    if (value <= -2147483648.0) {
        return INT32_MIN;
    }
    return static_cast<std::int32_t>(std::ceil(value));
}

std::int32_t clamp_cell(std::int32_t cell) {
    auto const limited = cell < GRID_SIZE - 1 ? cell : GRID_SIZE - 1;
    return limited > 0 ? limited : 0;
}

std::int32_t wide_cell(double position) {
    auto const bias = position < 0.0 ? -0x1.ffffffffffffcp-2 : 0.5;
    return clamp_cell(engine::saturating_truncation(position + bias));
}

std::int32_t narrow_cell(float position) {
    auto const bias = position < 0.0f ? -0.49999988f : 0.5f;
    return clamp_cell(engine::saturating_truncation(position + bias));
}

struct HeightRange {
    float minimum = FLT_MAX;
    float maximum = -FLT_MAX;

    void include(float value) {
        if (value > maximum) {
            maximum = value;
        }
        if (value < minimum) {
            minimum = value;
        }
    }
};
}

float BackgroundGenerator::remap_height(float height, float& blend) const {
    auto const limited = maximum_height > height ? height : maximum_height;
    auto const above_minimum = minimum_height < height ? limited : minimum_height;
    blend = inverse_height_range * (above_minimum - minimum_height);
    auto const inverse_blend = 1.0f - blend;
    auto const upper = base_heights[1] * blend;
    return base_heights[0] * inverse_blend + upper;
}

float BackgroundGenerator::perlin_height(std::int32_t row, std::int32_t column) const {
    auto const octaves = octave_count;
    if (octaves < 1) {
        return 0.0f;
    }
    auto const row_unit = static_cast<float>(row) / GRID_LAST_INDEX * 2.0f + -1.0f;
    auto const row_value = row_unit * blend_radius;
    auto const column_unit = static_cast<float>(column) / GRID_LAST_INDEX * 2.0f + -1.0f;
    auto const column_value = column_unit * blend_radius;
    auto const scale = inverse_perlin_size;
    std::array<float, 2> coordinate = {(column_value + perlin_offsets[0]) * scale, (row_value + perlin_offsets[1]) * scale};
    double sum = 0.0;
    for (std::int32_t octave = 0; octave < octaves; ++octave) {
        auto const noise = static_cast<double>(engine::perlin_noise(coordinate[0], coordinate[1]));
        sum = noise * octave_amplitudes[static_cast<std::size_t>(octave)] + sum;
        coordinate[0] = coordinate[0] + coordinate[0];
        coordinate[1] = coordinate[1] + coordinate[1];
    }
    return static_cast<float>(sum);
}

float BackgroundGenerator::blended_height(std::int32_t row, std::int32_t column, float terrain_free_height, float blend) const {
    auto const radius = blend_radius;
    auto const half_size = blend_half_size;
    auto const row_unit = static_cast<float>(row) / GRID_LAST_INDEX * 2.0f + -1.0f;
    auto const row_scaled = row_unit * radius;
    auto const negative_row_scaled = -(row_unit * radius);
    auto const row_scaled_wide = static_cast<double>(row_scaled);
    auto const column_unit = static_cast<float>(column) / GRID_LAST_INDEX * 2.0f + -1.0f;
    auto const column_scaled = column_unit * radius;
    auto const angle = std::atan2(column_scaled, negative_row_scaled);
    auto const angle_wide = static_cast<double>(angle);
    auto theta = angle < 0.0f ? angle_wide + engine::radians(360.0) : angle_wide;
    double edge_x;
    double edge_z;
    if (theta > engine::radians(45.0) && theta <= engine::radians(135.0)) {
        edge_x = static_cast<double>(half_size);
        edge_z = std::tan(theta + engine::radians(-90.0)) * edge_x;
    } else if (theta > engine::radians(135.0) && theta <= engine::radians(225.0)) {
        edge_z = static_cast<double>(half_size);
        edge_x = std::tan(theta + engine::radians(-180.0)) * -edge_z;
    } else if (theta > engine::radians(225.0) && theta <= engine::radians(315.0)) {
        edge_x = static_cast<double>(-half_size);
        edge_z = std::tan(theta + engine::radians(-270.0)) * edge_x;
    } else {
        theta = theta > engine::radians(180.0) ? theta + engine::radians(-360.0) : theta;
        edge_z = static_cast<double>(-half_size);
        edge_x = std::tan(theta) * -edge_z;
    }
    auto const radius_wide = static_cast<double>(radius);
    auto const circle_x = std::sin(theta) * radius_wide;
    auto const circle_z = radius_wide * -std::cos(theta);
    auto const circle_dx = circle_x - edge_x;
    auto const circle_dx_squared = circle_dx * circle_dx;
    auto const circle_dz = circle_z - edge_z;
    auto const circle_dz_squared = circle_dz * circle_dz;
    auto const edge_distance = std::sqrt(circle_dx_squared + circle_dz_squared);
    auto const point_dx = static_cast<double>(column_scaled) - edge_x;
    auto const point_dx_squared = point_dx * point_dx;
    auto const point_dz = row_scaled_wide - edge_z;
    auto const point_dz_squared = point_dz * point_dz;
    auto const point_distance = std::sqrt(point_dz_squared + point_dx_squared);
    auto const ratio = static_cast<float>(point_distance / edge_distance);
    auto edge_weight = unit_limited(ratio);
    auto const threshold = blend_threshold;
    if (half_size < threshold && threshold < radius) {
        auto const inverse_weight = 1.0f - edge_weight;
        auto const outer = radius * edge_weight;
        auto const mixed = half_size * inverse_weight + outer;
        edge_weight = 1.0f;
        if (!(mixed >= threshold)) {
            edge_weight = 0.0f;
            if (!(mixed <= half_size)) {
                auto const progress = (mixed - half_size) / (threshold - half_size);
                edge_weight = unit_limited(progress);
            }
        }
    }
    auto const terrain_height = terrain_edge_height(column_scaled, blend, row_scaled);
    auto const curve = unit_limited(
        engine::Spline::interpolate_hermite(edge_weight, 0.0f, 1.0f, blend_tangents[0], blend_tangents[1]));
    auto const inverse_curve = 1.0f - curve;
    auto const kept = terrain_free_height * curve;
    return terrain_height * inverse_curve + kept;
}

void BackgroundGenerator::build_background_height_grid(BackgroundHeightGridScope* scope) {
    scope->generator = this;
    scope->grid.reset();
    if (environment_rivers.empty()) {
        return;
    }
    auto const start_time = static_cast<std::uint32_t>(engine::System::milliseconds());
    auto const river_count = environment_rivers.size();
    auto created = std::make_unique<HeightGrid>();
    auto* const grid = created.get();
    grid->width = GRID_SIZE;
    grid->height = GRID_SIZE;
    grid->cells.assign(static_cast<std::size_t>(GRID_SIZE) * GRID_SIZE, 0.0f);
    scope->grid = std::move(created);
    HeightRange raw_range;
    for (std::int32_t row = 0; row < GRID_SIZE; ++row) {
        auto* const row_cells = grid->cells.data() + static_cast<std::int32_t>(grid->width * row);
        if (octave_count < 1) {
            std::memset(row_cells, 0, GRID_SIZE * sizeof(float));
            for (std::int32_t repeat = 0; repeat < GRID_SIZE; ++repeat) {
                raw_range.maximum = engine::propagating_maximum(raw_range.maximum, 0.0f);
                raw_range.minimum = engine::propagating_minimum(raw_range.minimum, 0.0f);
            }
            continue;
        }
        for (std::int32_t column = 0; column < GRID_SIZE; ++column) {
            auto const value = perlin_height(row, column);
            row_cells[column] = value;
            raw_range.include(value);
        }
    }
    auto const spread = std::fabs(raw_range.maximum - raw_range.minimum);
    auto const inverse_spread = 1.0f / spread;
    inverse_height_range = spread < 0x1p-22f ? spread : inverse_spread;
    minimum_height = raw_range.minimum;
    maximum_height = raw_range.maximum;
    HeightRange mapped_range;
    for (std::int32_t row = 0; row < GRID_SIZE; ++row) {
        if (!blends_with_terrain) {
            auto* const row_cells = grid->cells.data() + static_cast<std::int32_t>(grid->width * row);
            for (std::int32_t column = 0; column < GRID_SIZE; ++column) {
                float blend;
                auto const value = remap_height(row_cells[column], blend);
                row_cells[column] = value;
                mapped_range.include(value);
            }
            continue;
        }
        for (std::int32_t column = 0; column < GRID_SIZE; ++column) {
            auto const index = static_cast<std::int32_t>(grid->width * row + column);
            float blend;
            auto height = remap_height(grid->cells.data()[index], blend);
            if (blends_with_terrain) {
                height = blended_height(row, column, height, blend);
            }
            grid->cells.data()[index] = height;
            mapped_range.include(height);
        }
    }
    auto const mapped_spread = mapped_range.maximum - mapped_range.minimum;
    auto const mapped_inverse = 1.0f / mapped_spread;
    auto const normalization = mapped_spread != 0.0f ? mapped_inverse : mapped_spread;
    for (std::int32_t row = 0; row < GRID_SIZE; ++row) {
        auto* const row_cells = grid->cells.data() + static_cast<std::int64_t>(grid->width) * row;
        for (std::int32_t column = 0; column < GRID_SIZE; ++column) {
            auto const normalized = (row_cells[column] - mapped_range.minimum) * normalization;
            row_cells[column] = normalized > 0.0f ? std::fmin(normalized, 1.0f) : 0.0f;
        }
    }
    auto const loop_count = river_count > 1 ? river_count : 1;
    std::unique_ptr<PathPoints> path;
    for (std::size_t river_index = 0; river_index != loop_count; ++river_index) {
        auto const* const river = environment_rivers.data() + river_index;
        auto const start_blend = blend_for_angle(river->start_azimuth);
        auto const end_blend = blend_for_angle(river->end_azimuth);
        auto const scale = static_cast<double>(blend_half_size / blend_radius);
        auto const start_position_x = (static_cast<double>(start_blend.weights[0]) + -0.5) * scale * GRID_LAST_INDEX_WIDE + GRID_CENTER_WIDE;
        auto const start_x = wide_cell(start_position_x);
        auto const start_position_y = (static_cast<double>(start_blend.weights[1]) + -0.5) * scale * GRID_LAST_INDEX_WIDE + GRID_CENTER_WIDE;
        auto const start_y = wide_cell(start_position_y);
        auto const end_x = narrow_cell(end_blend.weights[0] * GRID_LAST_INDEX);
        auto const end_y = narrow_cell(end_blend.weights[1] * GRID_LAST_INDEX);
        auto const horizontal = std::abs(start_y - end_y);
        auto const vertical = std::abs(start_x - end_x);
        auto const longest = std::max(static_cast<std::uint32_t>(vertical), static_cast<std::uint32_t>(horizontal));
        auto const jump_limit = saturating_ceiling(static_cast<double>(static_cast<std::int32_t>(longest)) * 4.0);
        {
            PathFinder finder(grid, jump_limit);
            grid->blocking_threshold = 1.0f;
            path = finder.find(start_x, start_y, end_x, end_y, start_blend.direction, true);
        }
        if (path == nullptr) {
            engine::log_warning("RiverGenerator: Could not find river path (River %d/%d)\n", static_cast<std::int32_t>(river_index) + 1, static_cast<std::int32_t>(river_count));
            continue;
        }
        rivers.emplace_back(BackgroundRiver{.depth_factor = river->shore_slope});
        auto& new_river = rivers.back();
        auto const point_total = static_cast<std::int32_t>(path->size());
        double total_length = 0.0;
        std::array<float, 2> previous = {};
        for (std::uint32_t index = 0; point_total >= 1 && index < static_cast<std::uint32_t>(point_total); ++index) {
            if (index % 3 != 0 && index != path->size() - 1) {
                continue;
            }
            auto const& cell = (*path)[index];
            auto const radius = blend_radius;
            auto const fraction_x = static_cast<float>(cell.first) / GRID_LAST_INDEX;
            auto const fraction_y = static_cast<float>(cell.second) / GRID_LAST_INDEX;
            auto const unit_x = 2.0f * fraction_x + -1.0f;
            auto const unit_y = 2.0f * fraction_y + -1.0f;
            std::array<float, 2> const position = {unit_x * radius, unit_y * radius};
            new_river.points.push_back({.position = {position[0], position[1]}});
            if (index != 0) {
                auto const offset_x = position[0] - previous[0];
                auto const offset_y = position[1] - previous[1];
                auto const squared_x = offset_x * offset_x;
                auto const squared_y = offset_y * offset_y;
                total_length = total_length + static_cast<double>(std::sqrt(squared_x + squared_y));
            }
            previous = position;
        }
        auto point = new_river.points.begin();
        if (point != new_river.points.end()) {
            point->width = river->start_width;
            ++point;
            auto previous_x = new_river.points[0].position.x;
            auto previous_y = new_river.points[0].position.y;
            double running = 0.0;
            for (; point != new_river.points.end(); ++point) {
                auto const current_x = point->position.x;
                auto const current_y = point->position.y;
                auto const delta_x = current_x - previous_x;
                auto const squared_x = delta_x * delta_x;
                auto const delta_y = current_y - previous_y;
                auto const squared_y = delta_y * delta_y;
                running = running + static_cast<double>(std::sqrt(squared_x + squared_y));
                auto const fraction = static_cast<float>(running / total_length);
                auto const remaining = 1.0f - fraction;
                auto const end_part = river->end_width * fraction;
                point->width = river->start_width * remaining + end_part;
                previous_x = current_x;
                previous_y = current_y;
            }
        }
        path.reset();
    }
    auto const elapsed = static_cast<std::uint32_t>(engine::System::milliseconds()) - start_time;
    engine::log_notice("RiverGenerator: %d ms needed\n", static_cast<std::int32_t>(elapsed));
}

namespace {
constexpr std::int32_t HEIGHT_SAMPLE_CHUNK = 0x10;
}

void BackgroundGenerator::fill_height_sample_rows(std::int32_t size, double radius_squared, std::int32_t first, std::int32_t last) {
    if (first >= last) {
        return;
    }
    if (size < 1) {
        return;
    }
    auto const half = size / 2;
    auto const resolution_inverse = 1.0f / static_cast<float>(texture_resolution);
    auto const radius = blend_radius;
    auto const radius_scaled = radius * resolution_inverse;
    auto row = first;
    do {
        auto const row_offset = static_cast<double>(half - row);
        auto const row_squared = row_offset * row_offset;
        auto const row_base = static_cast<std::int64_t>(row * size);
        auto const row_coordinate = static_cast<float>(row);
        for (std::int64_t column = 0; column < size; ++column) {
            auto const column_offset = static_cast<double>(half - static_cast<std::int32_t>(column));
            auto height = 0.0f;
            if (row_squared + column_offset * column_offset < radius_squared) {
                auto const column_unit = resolution_inverse * static_cast<float>(column) * 2.0f + -1.0f;
                auto const x = column_unit * radius + radius_scaled;
                auto const row_unit = resolution_inverse * row_coordinate * 2.0f + -1.0f;
                auto const z = -row_unit * radius - radius_scaled;
                height = ground_height(x, fractal_noise(x, z), z, true);
            }
            height_samples[column + row_base] = height;
        }
        ++row;
    } while (row != last);
}

void BackgroundGenerator::generate_temp_heights() {
    if (!height_samples.empty()) {
        return;
    }
    auto const size = texture_resolution;
    auto const half_margin = static_cast<double>(size / 2 + 6);
    auto const radius_squared = half_margin * half_margin;
    if (size != 0) {
        height_samples.assign(static_cast<std::uint32_t>(size) * static_cast<std::uint32_t>(size), 0.0f);
    }
    engine::ParallelOptions const options = {.thread_count = worker_count, .priority = engine::parallel_priority()};
    engine::ParallelRangeBody const body = [this, size, radius_squared](std::int32_t first, std::int32_t last) {
        fill_height_sample_rows(size, radius_squared, first, last);
    };
    options.parallel_for_chunked(0, size, HEIGHT_SAMPLE_CHUNK, body);
}

namespace {
constexpr auto NINETY_DEGREES = 90.0f;

constexpr std::int32_t SECOND_RESIZE_CHUNK = 0x14;
}

struct LayerStack {
    std::vector<BackgroundTextureLayer> layers;

    void append_terrain_layers(std::int32_t layer_count, TerrainLayerValues const* layer_values, BackgroundLayerBitmaps const* bitmaps);
};

void LayerStack::append_terrain_layers(std::int32_t layer_count, TerrainLayerValues const* layer_values, BackgroundLayerBitmaps const* bitmaps) {
    for (std::int32_t index = 0; index < layer_count; ++index) {
        auto& element = layers.emplace_back();
        auto const& bitmap = bitmaps[index];
        auto const& source = layer_values[index];
        element.first_bitmap = engine::IntrusivePointer<engine::Bitmap>::retained(bitmap.first_bitmap.get());
        element.second_bitmap = engine::IntrusivePointer<engine::Bitmap>::retained(bitmap.second_bitmap.get());
        element.scales[0] = {.x = bitmap.first_scale, .y = bitmap.first_scale};
        element.scales[1] = {.x = bitmap.second_scale, .y = bitmap.second_scale};
        auto& values = element.values;
        values.name = source.name;
        for (std::size_t texture = 0; texture != values.textures.size(); ++texture) {
            values.textures[texture] = source.textures[texture];
        }
        values.autoplant_object = source.autoplant_object;
        for (std::size_t path = 0; path != values.listed_paths.size(); ++path) {
            values.listed_paths[path] = source.listed_paths[path];
        }
        values.assign_values(source);
    }
}

void BackgroundGenerator::append_environment_layers(engine::JobState* job, LayerStack& stack) {
    auto const resolution = texture_resolution;
    auto const resolution_value = static_cast<float>(resolution);
    auto const begin = background_layers.begin();
    auto const end = background_layers.end();
    for (auto layer = begin; layer != end; ++layer) {
        if (layer->texture.text.empty()) {
            continue;
        }
        if (!(layer->coverage > 0.0f)) {
            continue;
        }
        auto bitmap = engine::load_bitmap(*job, layer->texture);
        if (bitmap.get() == nullptr) {
            continue;
        }
        auto& element = stack.layers.emplace_back();
        element.values.autopaint_enabled = true;
        element.values.height_trapezoid.points = layer->height_trapezoid.points;
        std::ranges::sort(element.values.height_trapezoid.points);
        element.values.slope_trapezoid.points = layer->slope_trapezoid.points;
        for (auto& slope : element.values.slope_trapezoid.points) {
            slope = std::clamp(slope, 0.0f, NINETY_DEGREES);
        }
        std::ranges::sort(element.values.slope_trapezoid.points);
        element.values.strength_and_noise_strength = {layer->coverage, layer->noise};
        element.values.noise_scale = layer->noise_detail;
        element.values.noise_contrast = 1.0f;
        element.values.noise_bias = 0.5f;
        auto const limit = layer->repeats > 1.0f ? std::min(layer->repeats, static_cast<float>(texture_resolution)) : 1.0f;
        element.scales[0] = resize_to_resolution(resolution_value, resolution, limit, blend_radius, *bitmap.get(), true);
        if (!layer->plant_mask.text.empty()) {
            element.mask_bitmap = engine::load_bitmap(*job, layer->plant_mask);
            if (element.mask_bitmap.get() != nullptr) {
                element.scales[2] = resize_to_resolution(resolution_value, resolution, limit, blend_radius, *element.mask_bitmap.get(), false);
            }
        }
        element.first_bitmap = engine::IntrusivePointer<engine::Bitmap>::retained(bitmap.get());
    }
}

void BackgroundGenerator::clear_ground_alpha(std::int32_t resolution, std::uint32_t count) {
    ground_alpha.resize(count);
    if (resolution == 0) {
        return;
    }
    for (std::uint32_t index = count; index != 0; --index) {
        ground_alpha[index - 1] = 0;
    }
}

void BackgroundGenerator::generate_texture(engine::JobState* job, engine::Bitmap* ground_bitmap, std::int32_t layer_count, TerrainLayerValues const* layers,
                                             BackgroundLayerBitmaps const* bitmaps) {
    LayerStack environment_stack;
    LayerStack terrain_stack;
    WarningFlagScope const warning_scope(job->content().errors_as_warnings);
    append_environment_layers(job, environment_stack);
    if (layer_count >= 1) {
        terrain_stack.append_terrain_layers(layer_count, layers, bitmaps);
    }
    auto const resolution = texture_resolution;
    ground_bitmap->set_size({.width = resolution, .height = resolution});
    ground_alpha_resolution = resolution;
    clear_ground_alpha(resolution,static_cast<std::uint32_t>(resolution) * static_cast<std::uint32_t>(resolution));
    auto const resolution_value = static_cast<float>(texture_resolution);
    auto const blend_radius = this->blend_radius;
    if (height_samples.empty()) {
        generate_temp_heights();
    }
    engine::ParallelOptions const options = {.thread_count = worker_count, .priority = engine::parallel_priority()};
    auto const dispatches_with_priority = this->dispatches_with_priority;
    auto const inverse = 1.0f / resolution_value;
    auto const radius_step = blend_radius * inverse;
    auto const first_edge = (inverse * 0.0f * 2.0f - 1.0f) * blend_radius + radius_step;
    auto const second_edge = (inverse * 2.0f - 1.0f) * blend_radius + radius_step;
    auto const limit_radius = resolution / 2 + 2;
    BackgroundLayerTextureRows const rows = {.generator = this,
                                             .bitmap = ground_bitmap,
                                             .layer_count = layer_count,
                                             .cell_size = std::fabs(first_edge - second_edge),
                                             .size = resolution,
                                             .environment_layers = &environment_stack.layers,
                                             .terrain_layers = &terrain_stack.layers,
                                             .radius_squared = static_cast<double>(limit_radius) * static_cast<double>(limit_radius)};
    engine::ParallelRangeBody const body = [rows](std::int32_t first, std::int32_t last) { rows.shade(first, last); };
    if (dispatches_with_priority) {
        options.parallel_for_chunked(0, resolution, SECOND_RESIZE_CHUNK, body);
        return;
    }
    options.parallel_for(0, resolution, body);
}

namespace {
constexpr std::int32_t WATER_RING_COUNT = 6;

constexpr std::int32_t WATER_COLUMN_COUNT = 0x30;

constexpr std::size_t MAXIMUM_TERRAIN_LAYERS = 8;

constexpr float RING_EXPONENT = 40.0f;

constexpr std::uint32_t ground_material_flag_bits = 0x70;

constexpr std::int32_t MAXIMUM_OCTAVES = 32;

constexpr auto NEGATIVE_HALF_BIAS = -0.49999988f;
}

struct LayerVectors {
    std::vector<TerrainLayerValues> layers;
    std::vector<BackgroundLayerBitmaps> bitmaps;
};

void BackgroundGenerator::resize_layer_bitmap(engine::Bitmap* bitmap, float scale) const {
    auto const width = bitmap->size.width;
    auto const height = bitmap->size.height;
    auto const inverse_resolution = 1.0f / static_cast<float>(texture_resolution);
    auto const origin = inverse_resolution * 0.0f;
    auto const radius = blend_radius;
    auto const radius_step = radius * inverse_resolution;
    auto const start = (origin * 2.0f - 1.0f) * radius + radius_step;
    auto const end = (inverse_resolution * 2.0f - 1.0f) * radius + radius_step;
    auto const cell = std::fabs(start - end);
    auto const density = 1.0f / (scale * cell);
    auto const bias = density < 0.0f ? NEGATIVE_HALF_BIAS : 0.5f;
    auto const target = engine::saturating_truncation(density + bias);
    auto new_width = target < width ? target : width;
    auto new_height = target < height ? target : height;
    if (!(target > 1)) {
        new_width = 1;
        new_height = 1;
    }
    bitmap->resize({.width = new_width, .height = new_height}, true, true);
}

void BackgroundGenerator::collect_layer_bitmaps(engine::JobState* job, Terrain const* terrain, LayerVectors& vectors) {
    auto const layer_count = terrain->layer_count;
    auto const* const layer_base = terrain->texture_layers.data();
    for (std::int32_t index = 0; index < layer_count; ++index) {
        ASSERT(static_cast<std::size_t>(index) != MAXIMUM_TERRAIN_LAYERS);
        auto const& layer = layer_base[index];
        engine::IntrusivePointer<engine::Bitmap> first_holder;
        engine::IntrusivePointer<engine::Bitmap> second_holder;
        {
            WarningFlagScope const scope(job->content().errors_as_warnings);
            if (!layer.textures[0].text.empty()) {
                first_holder = engine::load_bitmap(*job, layer.textures[0]);
            }
            if (!layer.textures[1].text.empty()) {
                second_holder = engine::load_bitmap(*job, layer.textures[1]);
            }
        }
        if (first_holder.get() == nullptr && second_holder.get() == nullptr) {
            continue;
        }
        auto const first_scale = layer.texture_repeats[0];
        auto const second_scale = layer.texture_repeats[1];
        if (first_holder.get() != nullptr) {
            resize_layer_bitmap(first_holder.get(), first_scale);
        }
        if (second_holder.get() != nullptr) {
            resize_layer_bitmap(second_holder.get(), second_scale);
        }
        auto& element = vectors.bitmaps.emplace_back();
        element.first_scale = first_scale;
        element.second_scale = second_scale;
        element.second_bitmap = engine::IntrusivePointer<engine::Bitmap>::retained(second_holder.get());
        element.first_bitmap = engine::IntrusivePointer<engine::Bitmap>::retained(first_holder.get());
        vectors.layers.push_back(layer);
    }
}

void BackgroundGenerator::build_water_model(engine::StandardMesh* ground_mesh, engine::Model* water_model) {
    auto const ground_vertex_total = ground_mesh->get_vertex_count();
    if (ground_vertex_total < 1) {
        return;
    }
    auto const& ground_vertices = ground_mesh->vertices;
    auto below_water = false;
    for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(ground_vertex_total); ++index) {
        if (ground_vertices[index].position.y < 0.0f) {
            below_water = true;
            break;
        }
    }
    if (!below_water) {
        return;
    }
    auto* const water_mesh = new engine::StandardMesh();
    engine::IntrusivePointer<engine::StandardMesh> owned_mesh(water_mesh);
    auto material = engine::Material::create();
    material->set_name_text("water");
    water_model->add_material(material.get(), true);
    water_model->add_mesh(water_mesh);
    water_model->create_mesh_node(water_mesh);
    build_background_ring_mesh(WATER_RING_COUNT, WATER_COLUMN_COUNT, blend_half_size, blend_radius,
                               RING_EXPONENT, water_mesh, material.get(), 0);
    auto const water_vertex_total = water_mesh->get_vertex_count();
    if (water_vertex_total >= 1) {
        auto& water_vertices = water_mesh->vertices;
        for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(water_vertex_total); ++index) {
            auto& vertex = water_vertices[index];
            vertex.normal.x = 0.0f;
            vertex.normal.y = 1.0f;
            vertex.normal.z = 0.0f;
            vertex.color = 0xffffffffu;
        }
    }
    engine::log_verbose("Water: %d tris\n", water_mesh->node_container()->triangle_count());
}

void BackgroundGenerator::generate_models(engine::JobState* job, engine::IntrusivePointer<engine::Model>* ground_model,
                                            engine::IntrusivePointer<engine::Model>* water_model, engine::Bitmap* first_bitmap, engine::Bitmap* second_bitmap,
                                            std::int32_t mode) {
    auto const* const terrain = this->terrain;
    ground_object.reset();
    auto* const model = new engine::Model();
    engine::IntrusivePointer<engine::Model> model_reference(model);
    auto* const created_mesh = new engine::StandardMesh();
    engine::IntrusivePointer<engine::StandardMesh> owned_mesh(created_mesh);
    auto material = engine::Material::create();
    material->color = 0xffffffffu;
    material->set_specular(0xff000000u, 1);
    material->set_name_text("ground");
    {
        engine::FilePath texture_path("bo.png");
        material->set_texture_moved(texture_path);
    }
    material->flags = material->flags | ground_material_flag_bits;
    model->add_material(material.get(), true);
    {
        auto const base_range = static_cast<double>(std::fabs(base_heights[1] - base_heights[0]));
        auto const persistence = static_cast<double>(perlin_persistence);
        double amplitude = 1.0;
        std::int32_t octave = 0;
        bool continues;
        do {
            octave_amplitudes[static_cast<std::size_t>(octave)] = amplitude;
            auto const previous_octave = octave;
            amplitude = amplitude * persistence;
            auto const scaled = amplitude * base_range;
            ++octave;
            continues = !(scaled < 0.25) && previous_octave < MAXIMUM_OCTAVES - 1;
        } while (continues);
        octave_count = octave;
    }
    engine::pump_job_progress(job, false);
    rivers.clear();
    {
        BackgroundHeightGridScope scope;
        build_background_height_grid(&scope);
    }
    engine::pump_job_progress(job, false);
    build_background_ring_mesh(detail_resolutions[0], detail_resolutions[1], blend_half_size, blend_radius,
                               RING_EXPONENT, created_mesh, material.get(), 1);
    engine::pump_job_progress(job, false);
    generate_ground(created_mesh);
    engine::pump_job_progress(job, false);
    auto* mesh = created_mesh;
    auto const triangle_total = mesh->node_container()->triangle_count();
    bool found_below_water = false;
    if (ground_model != nullptr) {
        remove_background_triangles_below_water(mesh, &found_below_water);
        engine::pump_job_progress(job, false);
        auto const remaining_total = static_cast<std::int32_t>(mesh->node_container()->triangle_count());
        auto const scaled_total = detail_blend * static_cast<float>(static_cast<std::int32_t>(triangle_total));
        auto const bias = scaled_total < 0.0f ? NEGATIVE_HALF_BIAS : 0.5f;
        auto const rounded_total = engine::saturating_truncation(scaled_total + bias);
        auto const limited_total = rounded_total < remaining_total ? rounded_total : remaining_total;
        auto const target_total = rounded_total > 0 ? limited_total : 0;
        if (target_total < remaining_total) {
            auto reduced = reduce_background_mesh(nullptr, job, mesh, target_total);
            owned_mesh = {};
            auto* const reduced_mesh = reduced.release_ownership();
            ASSERT(reduced_mesh != nullptr);
            mesh = reduced_mesh;
            owned_mesh.reset(mesh);
        }
        engine::pump_job_progress(job, false);
        compute_background_vertex_normals(mesh);
    }
    model->add_mesh(mesh);
    if (water_model != nullptr) {
        if (found_below_water) {
            auto* const water = new engine::Model();
            engine::IntrusivePointer<engine::Model> water_reference(water);
            build_water_model(mesh, water);
            water_model->reset(water_reference.release_ownership());
        } else {
            water_model->reset();
        }
    }
    model->create_mesh_node(mesh);
    material.reset();
    if (ground_model != nullptr) {
        ground_model->reset(model_reference.release_ownership());
    } else {
        model_reference.reset();
    }
    if (first_bitmap != nullptr) {
        LayerVectors vectors;
        std::int32_t layer_total = 0;
        if (terrain != nullptr && terrain->layer_count >= 1) {
            collect_layer_bitmaps(job, terrain, vectors);
        }
        layer_total = static_cast<std::int32_t>(vectors.layers.size());
        generate_texture(job, first_bitmap, layer_total, vectors.layers.data(), vectors.bitmaps.data());
    }
    if (second_bitmap != nullptr) {
        generate_normal_texture(second_bitmap, mode);
    }
    height_samples.clear();
    auto previous_ground_object = std::exchange(ground_object, std::move(owned_mesh));
    {
        engine::FilePath path;
        mesh->bounds(*job, path);
    }
    previous_ground_object.reset();
    model_reference.reset();
}

namespace {
constexpr auto MINIMUM_LENGTH = 0x1p-22f;

constexpr std::int32_t MINIMUM_CHUNK = 10;

constexpr std::int32_t CHUNK_DIVISOR = 100;

constexpr std::int32_t normal_map_mode_two_channel = 2;

struct NormalMapRows {
    BackgroundGenerator const* generator = nullptr;
    std::int32_t size = 0;
    float step_x = 0;
    float step_z = 0;
    std::uint8_t mode = 0;
    engine::Bitmap* bitmap = nullptr;
};

std::int32_t pixel_channel(float value) {
    auto const bias = value >= 0.0f ? 0.5f : -0.49999988f;
    auto const rounded = static_cast<std::int32_t>(value + bias);
    auto const limited = rounded < 255 ? rounded : 255;
    return limited > 1 ? limited : 1;
}

float perturbed(float component) {
    auto const noise = engine::random_fraction() * 2.0 + -1.0;
    return static_cast<float>(noise * (static_cast<double>(0.1f)) + static_cast<double>(component));
}

std::uint32_t pixel_color(std::uint8_t mode, float first, float second, float third) {
    auto const length = std::sqrt(first * first + second * second + third * third);
    auto mapped_first = 128.0f;
    auto mapped_third = 128.0f;
    auto normalized_second = 0.0f;
    if (!(length < MINIMUM_LENGTH)) {
        auto const inverse = 1.0f / length;
        normalized_second = second * inverse;
        mapped_first = 127.0f * (first * inverse) + 128.0f;
        mapped_third = 127.0f * (third * inverse) + 128.0f;
    }
    auto const red = static_cast<std::uint32_t>(pixel_channel(mapped_first));
    if (mode == normal_map_mode_two_channel) {
        return red | static_cast<std::uint32_t>(pixel_channel(mapped_third)) << 8;
    }
    if (mode == 1) {
        auto const alpha = static_cast<std::uint32_t>(pixel_channel(mapped_third));
        return red << 8 | red << 16 | alpha << 24 | red;
    }
    auto const green = static_cast<std::uint32_t>(pixel_channel(normalized_second * 127.0f + 128.0f));
    auto const blue = static_cast<std::uint32_t>(pixel_channel(mapped_third));
    return red | green << 8 | blue << 16;
}

void fill_normal_map_rows(NormalMapRows const& rows, std::int32_t first, std::int32_t last) {
    if (first >= last) {
        return;
    }
    auto const size = rows.size;
    if (size < 1) {
        return;
    }
    auto const& generator = *rows.generator;
    for (std::int64_t row = first; row != last; ++row) {
        auto const previous_row = static_cast<std::int32_t>(row) - (row > 0 ? 1 : 0);
        auto const next_row = static_cast<std::int32_t>(row) + (row < size - 1 ? 1 : 0);
        auto const row_base = size * static_cast<std::int32_t>(row);
        for (std::int64_t column = 0; column < size; ++column) {
            auto const previous_column = column == 0 ? 0 : static_cast<std::int32_t>(column) - 1;
            auto const next_column = static_cast<std::int32_t>(column) + (column < size - 1 ? 1 : 0);
            auto const* const heights = generator.height_samples.data();
            auto const left = heights[static_cast<std::int64_t>(previous_column + row_base)];
            auto const right = heights[static_cast<std::int64_t>(next_column + row_base)];
            auto const above = heights[column + static_cast<std::int64_t>(previous_row * size)];
            auto const below = heights[column + static_cast<std::int64_t>(next_row * size)];
            engine::Vector3<float> const horizontal = {.x = rows.step_x, .y = right - left, .z = 0.0f};
            engine::Vector3<float> const vertical = {.x = 0.0f, .y = below - above, .z = -rows.step_z};
            engine::Vector3<float> normal;
            engine::cross_dispatched(horizontal, vertical, normal);
            auto const length = std::sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
            if (!(length < MINIMUM_LENGTH)) {
                auto const inverse = 1.0f / length;
                normal.x = normal.x * inverse;
                normal.y = normal.y * inverse;
                normal.z = normal.z * inverse;
            } else {
                normal = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
            }
            normal.x = perturbed(normal.x);
            normal.y = perturbed(normal.y);
            normal.z = perturbed(normal.z);
            auto* const bitmap = rows.bitmap;
            bitmap->pixels[row * bitmap->size.width + column] = pixel_color(rows.mode, normal.x, normal.y, normal.z);
        }
    }
}
}

void BackgroundGenerator::generate_normal_texture(engine::Bitmap* bitmap, std::int32_t mode) {
    auto const size = texture_resolution;
    bitmap->set_size({.width = size, .height = size});
    if (height_samples.empty()) {
        generate_temp_heights();
    }
    auto const resolution = static_cast<float>(texture_resolution);
    auto const radius = blend_radius;
    auto const dispatches_with_priority = this->dispatches_with_priority;
    engine::ParallelOptions const options = {.thread_count = worker_count, .priority = engine::parallel_priority()};
    auto const inverse = 1.0f / resolution;
    auto const radius_scaled = radius * inverse;
    auto const first_unit = -1.0f;
    auto const second_unit = 2.0f * inverse - 1.0f;
    auto const first_edge = first_unit * radius + radius_scaled;
    auto const second_edge = second_unit * radius + radius_scaled;
    auto const edge_difference = std::fabs(first_edge - second_edge);
    auto const step = edge_difference + edge_difference;
    NormalMapRows const rows = {.generator = this,
                                .size = size,
                                .step_x = step,
                                .step_z = step,
                                .mode = static_cast<std::uint8_t>(mode),
                                .bitmap = bitmap};
    engine::ParallelRangeBody const body = [rows](std::int32_t first, std::int32_t last) { fill_normal_map_rows(rows, first, last); };
    if (dispatches_with_priority) {
        auto const chunk = std::max(size / CHUNK_DIVISOR, MINIMUM_CHUNK);
        options.parallel_for_chunked(0, size, chunk, body);
        return;
    }
    options.parallel_for(0, size, body);
}

float BackgroundGenerator::fold_direction(float value) {
    auto const clamped = std::fmin(std::fabs(value), 1.0f);
    auto selected = value < 0.0f ? clamped : 0.0f;
    selected = value > 0.0f ? clamped : selected;
    auto const root = std::fabs(std::sqrt(selected));
    return value < 0.0f ? -root : root;
}

namespace {
constexpr auto LAST_QUARTER_START = engine::radians(315.0);
}

void BackgroundGenerator::build_background_ring_mesh(std::int32_t ring_count, std::int32_t column_count, float inner_radius, float outer_radius,
                                                       float exponent, engine::StandardMesh* mesh, engine::RefObject* material, std::int32_t add_center) {
    auto const ring_stride = ring_count + 1;
    auto const triangle_total = (add_center != 0 ? column_count : 0) + ((ring_count * column_count) << 1);
    auto const vertex_total = ring_stride * column_count + add_center;
    mesh->resize_node_entries(triangle_total, false);
    mesh->resize_vertices(vertex_total, false);
    mesh->clear_vertices();
    auto& vertices = mesh->vertices;
    auto const set_triangle = [&](std::int32_t index, std::int32_t first, std::int32_t second, std::int32_t third) {
        engine::StandardFace const entry(first, second, third, material);
        mesh->set_node_entry(index, entry);
    };
    if (ring_count >= 0 && column_count >= 1) {
        auto const angular_step = engine::radians(360.0) / static_cast<double>(column_count);
        auto const ring_count_float = static_cast<float>(ring_count);
        auto const radius_span = outer_radius - inner_radius;
        auto const exponent_offset = exponent + -1.0f;
        float first_edge = 0.0f;
        float second_edge = 0.0f;
        for (std::int64_t ring = 0; ring != ring_stride; ++ring) {
            auto blend = static_cast<float>(ring) / ring_count_float;
            if (exponent > 1.0f) {
                blend = (powf(exponent, blend) + -1.0f) / exponent_offset;
            }
            auto const radius = blend * radius_span + inner_radius;
            auto const negative_radius = -radius;
            auto const inverse_blend = 1.0f - blend;
            for (std::int64_t column = 0; column != column_count; ++column) {
                auto angle = angular_step * static_cast<double>(column) + engine::radians(-45.0);
                auto const theta = angle;
                auto const above_first = !(theta <= engine::radians(45.0));
                if (!above_first || theta > LAST_QUARTER_START) {
                    angle = theta > LAST_QUARTER_START ? angle + static_cast<double>(engine::radians(-360.0f)) : angle;
                    auto const fraction = static_cast<float>((angle + engine::radians(45.0)) / engine::radians(90.0));
                    first_edge = (fraction + fraction) * radius + negative_radius;
                    second_edge = negative_radius;
                } else if (theta > engine::radians(45.0) && theta <= engine::radians(135.0)) {
                    auto const fraction = static_cast<float>((theta + engine::radians(-45.0)) / engine::radians(90.0));
                    first_edge = radius;
                    second_edge = (fraction + fraction) * radius + negative_radius;
                } else if (theta > engine::radians(135.0) && theta <= engine::radians(225.0)) {
                    auto const fraction = static_cast<float>((theta + engine::radians(-135.0)) / engine::radians(90.0));
                    first_edge = fraction * -2.0f * radius + radius;
                    second_edge = radius;
                } else {
                    auto const fraction = static_cast<float>((theta + engine::radians(-225.0)) / engine::radians(90.0));
                    auto const mirrored = fraction * -2.0f * radius + radius;
                    auto const above_last = theta > engine::radians(225.0) ? !(theta <= LAST_QUARTER_START) : true;
                    first_edge = above_last ? first_edge : negative_radius;
                    second_edge = above_last ? second_edge : mirrored;
                }
                auto const sine = std::sin(angle);
                auto const cosine = std::cos(angle);
                auto const along_x = static_cast<float>(sine * static_cast<double>(radius));
                auto const along_z = static_cast<float>(-(cosine * static_cast<double>(radius)));
                auto const scaled_x = blend * along_x;
                auto const x = inverse_blend * first_edge + scaled_x;
                auto const scaled_z = blend * along_z;
                auto const z = inverse_blend * second_edge + scaled_z;
                auto& vertex = vertices[ring + column * static_cast<std::int64_t>(ring_stride)];
                vertex.position.x = x;
                vertex.position.y = 0.0f;
                vertex.position.z = z;
            }
        }
    }
    if (add_center != 0) {
        auto& center = vertices[vertex_total - 1];
        center.position.y = 0.0f;
        center.position.z = 0.0f;
        center.position.x = 0.0f;
    }
    std::int32_t triangle_index = 0;
    if (ring_count >= 1) {
        for (std::int32_t ring = 0; ring != ring_count;) {
            std::int32_t last_column_offset = 0;
            if (column_count >= 2) {
                auto column_base = ring;
                for (std::int32_t remaining = column_count - 1; remaining != 0; --remaining) {
                    auto const next = column_base + 1;
                    auto const next_column = next + ring_count;
                    set_triangle(triangle_index, column_base, next_column, next);
                    set_triangle(triangle_index + 1, next, next_column, ring_count + column_base + 2);
                    column_base += ring_stride;
                    triangle_index += 2;
                }
                last_column_offset = column_count - 1;
            }
            auto const next_ring = ring + 1;
            auto const offset = last_column_offset * ring_stride;
            auto const last_column_ring = offset + ring;
            auto const last_column_next = offset + next_ring;
            set_triangle(triangle_index, last_column_ring, ring, last_column_next);
            set_triangle(triangle_index + 1, last_column_next, ring, next_ring);
            triangle_index += 2;
            ring = next_ring;
        }
    }
    if (add_center != 0) {
        auto const center = vertex_total - 1;
        std::int32_t last_column = 0;
        if (column_count >= 2) {
            std::int32_t column_vertex = 0;
            for (std::int32_t remaining = column_count - 1; remaining != 0; --remaining) {
                set_triangle(triangle_index, column_vertex, center, ring_stride + column_vertex);
                ++triangle_index;
                column_vertex += ring_stride;
            }
            last_column = column_count - 1;
        }
        set_triangle(triangle_index, last_column * ring_stride, center, 0);
    }
}
}
