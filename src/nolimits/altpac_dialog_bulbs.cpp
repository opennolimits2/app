#include "nolimits/altpac_dialog.hpp"

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/gui.hpp"
#include "engine/job_state.hpp"
#include "engine/lightwave/lightwave_export.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/scene_model.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/text_format.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
struct AltpacBulbPoint {
    float x;
    float y;
    float z;
    float texture_u;
    float texture_v;
    std::int32_t material_index;
};

struct AltpacBulbPlacement {
    float z_offset;
    float half_width;
    float half_depth;
};

constexpr std::int32_t ELLIPSE_SAMPLE_COUNT = 0x400;
constexpr std::int32_t SPECIAL_MATERIAL_COUNT = 3;
constexpr std::int32_t SPECIAL_RING_COUNT = 16;
constexpr float PLACEMENT_CENTER_DISTANCE = 0.0092f;

constexpr std::array<AltpacBulbPlacement, SPECIAL_RING_COUNT> SPECIAL_PLACEMENTS = {{
    {.z_offset = 0.0f, .half_width = 1.765f, .half_depth = 0.5079f},
    {.z_offset = -1.5f, .half_width = 1.637f, .half_depth = 0.5094f},
    {.z_offset = -2.879f, .half_width = 1.511f, .half_depth = 0.4314f},
    {.z_offset = -4.171f, .half_width = 1.397f, .half_depth = 0.3969f},
    {.z_offset = -5.405f, .half_width = 1.286f, .half_depth = 0.3634f},
    {.z_offset = -8.625f, .half_width = 1.0f, .half_depth = 0.277f},
    {.z_offset = -9.558f, .half_width = 0.917f, .half_depth = 0.252f},
    {.z_offset = -10.403f, .half_width = 0.827f, .half_depth = 0.225f},
    {.z_offset = -11.213f, .half_width = 0.757f, .half_depth = 0.204f},
    {.z_offset = -11.898f, .half_width = 0.699f, .half_depth = 0.186f},
    {.z_offset = -12.46f, .half_width = 0.649f, .half_depth = 0.171f},
    {.z_offset = -12.977f, .half_width = 0.608f, .half_depth = 0.159f},
    {.z_offset = -13.452f, .half_width = 0.571f, .half_depth = 0.148f},
    {.z_offset = -13.883f, .half_width = 0.53f, .half_depth = 0.13599999f},
    {.z_offset = -14.285f, .half_width = 0.495f, .half_depth = 0.124f},
    {.z_offset = -14.649f, .half_width = 0.463f, .half_depth = 0.115f},
}};

std::int32_t placement_index(float normalized) {
    if (!(normalized > 0.33333334f)) {
        return 0;
    }
    if (!(normalized > 0.6666667f)) {
        return 1;
    }
    return 2;
}

void add_bulb_point(std::vector<AltpacBulbPoint>& points, std::int32_t material_index, float x, float z, float texture_u, float minimum_distance) {
    for (auto const& point : points) {
        auto const difference_x = point.x - x;
        auto const difference_z = point.z - z;
        auto const squared_y = point.y * point.y;
        auto const planar = difference_x * difference_x + squared_y;
        auto const distance = std::sqrt(difference_z * difference_z + planar);
        if (distance < minimum_distance) {
            return;
        }
    }
    points.push_back({.x = x, .y = 0.0f, .z = z, .texture_u = texture_u, .texture_v = 0.5f, .material_index = material_index});
}

void add_bulb_ellipse(std::vector<AltpacBulbPoint>& points, std::int32_t material_index, float z_offset, float radius_x, float radius_z,
                      float texture_u, float minimum_distance) {
    std::vector<engine::Vector2<float>> samples(ELLIPSE_SAMPLE_COUNT);
    for (std::int32_t index = 0; index != ELLIPSE_SAMPLE_COUNT; ++index) {
        auto const angle = static_cast<float>(index) * 0.0061359233f;
        auto const sine = std::sin(angle);
        auto const cosine = std::cos(angle);
        samples[static_cast<std::size_t>(index)] = {.x = cosine * radius_x, .y = sine * radius_z};
    }
    double perimeter = 0.0;
    for (std::int32_t index = 1; index != ELLIPSE_SAMPLE_COUNT + 1; ++index) {
        auto const& current = samples[static_cast<std::size_t>(index - 1)];
        auto const& next = samples[static_cast<std::size_t>(index & (ELLIPSE_SAMPLE_COUNT - 1))];
        auto const difference_x = current.x - next.x;
        auto const difference_y = current.y - next.y;
        auto const squared_y = difference_y * difference_y;
        auto const length = std::sqrt(difference_x * difference_x + squared_y);
        perimeter = perimeter + static_cast<double>(length);
    }
    auto const estimate = engine::saturating_truncation(std::floor(perimeter / 0.092f)) & static_cast<std::int32_t>(0xfffffffe);
    auto const count = estimate > 1 ? estimate : 1;
    if (samples.size() <= 1) {
        return;
    }
    auto const spacing = static_cast<float>(perimeter / static_cast<double>(count));
    for (std::int32_t index = 0; index != count; ++index) {
        auto const target = static_cast<double>(spacing * static_cast<float>(index));
        double accumulated = 0.0;
        std::size_t sample = 0;
        engine::Vector2<float> point{};
        for (;;) {
            if (sample == static_cast<std::size_t>(ELLIPSE_SAMPLE_COUNT)) {
                break;
            }
            auto const previous = accumulated;
            auto const& current = samples[sample];
            ++sample;
            auto const& next = samples[sample & static_cast<std::size_t>(ELLIPSE_SAMPLE_COUNT - 1)];
            auto const delta_x = next.x - current.x;
            auto const delta_y = next.y - current.y;
            auto const squared_y = delta_y * delta_y;
            auto const segment = static_cast<double>(std::sqrt(delta_x * delta_x + squared_y));
            accumulated = previous + segment;
            if (!(accumulated >= target)) {
                continue;
            }
            auto const fraction = static_cast<float>((target - previous) / segment);
            auto const scaled_x = delta_x * fraction;
            auto const scaled_y = delta_y * fraction;
            point = {.x = current.x + scaled_x, .y = current.y + scaled_y};
            break;
        }
        add_bulb_point(points, material_index, point.x + radius_x, point.y + z_offset, texture_u, minimum_distance);
    }
}

void add_bulb_pattern(std::vector<AltpacBulbPoint>& points, float z_offset, float half_width, float half_depth, std::int32_t row) {
    auto const texture_u = static_cast<float>((static_cast<double>(row) + 0.5) * 0.0625);
    auto const smaller = half_depth < half_width ? half_depth : half_width;
    auto ring_count = engine::saturating_truncation(std::floor((smaller + smaller) / 0.092f));
    if ((ring_count & 1) == 0) {
        auto const zero = 0.0f;
        auto const from_width = zero / half_width;
        auto const from_depth = zero / half_depth;
        auto const normalized = (from_width + from_depth) * 0.5f;
        add_bulb_point(points, placement_index(normalized), 0.0f, z_offset, texture_u, PLACEMENT_CENTER_DISTANCE);
    }
    if (ring_count < 1) {
        return;
    }
    auto step_x = (half_width + half_width) / static_cast<float>(ring_count);
    auto step_z = (half_depth + half_depth) / static_cast<float>(ring_count);
    auto const outer_rings = static_cast<std::uint32_t>(ring_count + 1) >> 1;
    for (std::uint32_t ring = 0; ring != outer_rings; ++ring) {
        auto const ring_value = static_cast<float>(static_cast<std::int32_t>(ring));
        auto const radius_x = half_width - ring_value * step_x;
        auto const radius_z = half_depth - ring_value * step_z;
        auto const normalized = (radius_x / half_width + radius_z / half_depth) * 0.5f;
        add_bulb_ellipse(points, placement_index(normalized), z_offset, radius_x, radius_z, texture_u, PLACEMENT_CENTER_DISTANCE);
    }
    auto const larger = step_x < step_z ? step_z : step_x;
    auto const divisor = engine::saturating_truncation(std::floor(static_cast<double>(larger) / 0x1.c432ca6666666p-4));
    if (divisor <= 1) {
        return;
    }
    auto const total_rings = static_cast<std::int32_t>((static_cast<std::uint32_t>(divisor) * 2u - 2u) * outer_rings);
    if (total_rings < 1) {
        return;
    }
    auto const divisor_value = static_cast<float>(divisor);
    step_x = step_x / divisor_value;
    step_z = step_z / divisor_value;
    for (std::int32_t ring = 0; ring != total_rings; ++ring) {
        auto const ring_value = static_cast<float>(ring);
        auto const radius_x = half_width - ring_value * step_x;
        if (!(radius_x > 0.0f)) {
            continue;
        }
        auto const radius_z = half_depth - ring_value * step_z;
        if (!(radius_z > 0.0f)) {
            continue;
        }
        auto const normalized = (radius_x / half_width + radius_z / half_depth) * 0.5f;
        add_bulb_ellipse(points, placement_index(normalized), z_offset, radius_x, radius_z, texture_u, 0.083720006f);
    }
}

void name_first_mesh_node(engine::Model* model, char const* name) {
    auto const nodes = static_cast<std::int32_t>(model->node_count());
    for (std::int32_t index = 0; index < nodes; ++index) {
        auto* const node = model->node_at(index);
        if (node->owner != nullptr) {
            node->set_name_text(name);
            break;
        }
    }
}

void write_lightwave_model(engine::JobState& job, engine::Model* model, engine::FilePath const& file_path) {
    engine::FilePath directory(file_path);
    directory.reduce_to_directory();
    bool placeholder_texture_used = false;
    auto exported = engine::export_lightwave_model(model, directory, file_path, engine::LightWaveExportFlag::second_uv_map, &placeholder_texture_used);
    if (exported.object == nullptr) {
        return;
    }
    auto const file = engine::open_normal_file(file_path);
    if (file == nullptr) {
        return;
    }
    bool verbose = false;
    engine::write_lightwave_object(&verbose, job, exported.object.get(), file.get());
}
}

engine::IntrusivePointer<engine::Model> altpac_create_model() {
    auto* const model = new engine::Model();
    return engine::IntrusivePointer<engine::Model>{model};
}

void AltpacDialogImpl::generate_altpac_bulb_model(engine::JobState& job, engine::FilePath const& path, std::int32_t width, std::int32_t height) const {
    engine::SceneLoadOptions options;
    engine::IntrusivePointer<engine::Model> scene;
    {
        engine::FilePath const source("base:data/experimental/lamptool/bulb.lwo");
        engine::FilePath const directory;
        scene = engine::load_scene_model(job, source, directory, &options);
    }
    if (scene.get() == nullptr) {
        return;
    }
    auto* const model = scene.get();
    model->merge_meshes();
    if (!model->has_meshes()) {
        return;
    }
    auto const mesh = model->mesh_reference(0);
    auto* const standard = mesh->as_standard_mesh();
    if (standard == nullptr) {
        return;
    }
    auto output = altpac_create_model();
    auto material = engine::Material::create();
    material->set_name_text("mat");
    {
        engine::FilePath texture("bulb.png");
        material->set_texture_moved(texture);
    }
    engine::AxisAlignedBoundingBox box;
    standard->compute_axis_aligned_bounding_box(&box, nullptr);
    output->add_material(material.get(), true);
    auto const extent_x = box.half_extents.x;
    auto const extent_z = box.half_extents.z;
    std::string name;
    if (height >= 1 && width >= 1) {
        auto const width_value = static_cast<float>(width);
        auto const height_value = static_cast<float>(height);
        for (std::int32_t row = 0; row != height; ++row) {
            auto const texture_v = (static_cast<float>(row) + 0.5f) / height_value;
            auto const offset_z = extent_z * static_cast<float>(row << 2);
            for (std::int32_t column = 0; column != width; ++column) {
                auto clone = standard->clone();
                engine::format_text(name, "bulb%dx%d_%d_%d", width, height, column, row);
                clone->set_name(name);
                auto const vertex_count = clone->get_vertex_count();
                if (vertex_count >= 1) {
                    auto const texture_u = (static_cast<float>(column) + 0.5f) / width_value;
                    auto const offset_x = extent_x * static_cast<float>(column << 2);
                    for (std::int32_t index = 0; index != vertex_count; ++index) {
                        auto& vertex = clone->vertices[index];
                        vertex.texture_coordinates[1] = {.x = texture_u, .y = texture_v};
                        vertex.position.x = offset_x + vertex.position.x;
                        vertex.position.y = 0.0f + vertex.position.y;
                        vertex.position.z = vertex.position.z - offset_z;
                    }
                }
                clone->assign_material(material.get());
                output->add_mesh(clone.get());
                static_cast<void>(output->create_mesh_node(clone.get()));
            }
        }
    }
    output->update_material_list();
    output->merge_meshes();
    if (output->has_meshes()) {
        engine::format_text(name, "bulb%dx%d", width, height);
        auto const nodes = static_cast<std::int32_t>(output->node_count());
        for (std::int32_t index = 0; index < nodes; ++index) {
            auto* const node = output->node_at(index);
            if (node->owner != nullptr) {
                node->set_name(name);
                break;
            }
        }
        output->mesh_at(0)->set_name(name);
    }
    write_lightwave_model(job, output.get(), path);
}

void AltpacDialog::on_generate_special() {
    engine::FilePath chosen;
    {
        engine::FilePath const default_path("bulbs.lwo");
        if (!choose_file("Save LWO File", ".lwo", "nolimits::NLAltpacDialog::onGenerateSpecial", &default_path, "Lightwave 6.0 Model (*.lwo)|*.lwo||", &chosen, nullptr)) {
            return;
        }
    }
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    engine::JobState job;
    engine::SceneLoadOptions options;
    std::vector<AltpacBulbPoint> points;
    for (std::int32_t row = 0; row != SPECIAL_RING_COUNT; ++row) {
        auto const& placement = SPECIAL_PLACEMENTS[static_cast<std::size_t>(row)];
        add_bulb_pattern(points, placement.z_offset, placement.half_width, placement.half_depth, row);
    }
    engine::IntrusivePointer<engine::Model> scene;
    {
        engine::FilePath const source("base:data/experimental/lamptool/bulb2.lwo");
        engine::FilePath const directory;
        scene = engine::load_scene_model(job, source, directory, &options);
    }
    if (scene.get() == nullptr) {
        return;
    }
    auto* const model = scene.get();
    model->merge_meshes();
    if (!model->has_meshes()) {
        return;
    }
    auto const mesh = model->mesh_reference(0);
    auto* const standard = mesh->as_standard_mesh();
    if (standard == nullptr) {
        return;
    }
    auto output = altpac_create_model();
    std::array<engine::IntrusivePointer<engine::Material>, SPECIAL_MATERIAL_COUNT> materials;
    std::string name;
    for (std::int32_t index = 0; index != SPECIAL_MATERIAL_COUNT; ++index) {
        name.clear();
        engine::format_text(name, "mat%d", index + 1);
        materials[static_cast<std::size_t>(index)] = engine::Material::create();
        auto* const raw_material = materials[static_cast<std::size_t>(index)].get();
        raw_material->set_name(name);
        {
            engine::FilePath texture("bulb.png");
            raw_material->set_texture_moved(texture);
        }
        output->add_material(raw_material, true);
    }
    engine::AxisAlignedBoundingBox box;
    standard->compute_axis_aligned_bounding_box(&box, nullptr);
    for (auto const& point : points) {
        auto clone = standard->clone();
        auto const vertex_count = clone->get_vertex_count();
        if (vertex_count >= 1) {
            for (std::int32_t index = 0; index != vertex_count; ++index) {
                auto& vertex = clone->vertices[index];
                vertex.texture_coordinates[1] = {.x = point.texture_u, .y = point.texture_v};
                vertex.position.x = point.x + vertex.position.x;
                vertex.position.y = point.y + vertex.position.y;
                vertex.position.z = point.z + vertex.position.z;
            }
        }
        auto const clamped_index = point.material_index < SPECIAL_MATERIAL_COUNT - 1 ? point.material_index : SPECIAL_MATERIAL_COUNT - 1;
        auto const material_index = clamped_index > 0 ? clamped_index : 0;
        clone->assign_material(materials[static_cast<std::size_t>(material_index)].get());
        output->add_mesh(clone.get());
        static_cast<void>(output->create_mesh_node(clone.get()));
    }
    output->update_material_list();
    output->merge_meshes();
    if (output->has_meshes()) {
        name_first_mesh_node(output.get(), "bulbs");
        output->mesh_at(0)->set_name_text("bulbs");
    }
    write_lightwave_model(job, output.get(), chosen);
}
}
