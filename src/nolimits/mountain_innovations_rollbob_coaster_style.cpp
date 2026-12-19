#include "nolimits/mountain_innovations_rollbob_coaster_style.hpp"

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "engine/lightwave/layer_lwo2.hpp"
#include "engine/lightwave/lightwave_object.hpp"
#include "engine/lightwave/lightwave_object_loader.hpp"
#include "engine/lightwave/object_lwo2.hpp"
#include "engine/lightwave/point_list_lwo2.hpp"
#include "engine/lightwave/polygon_lwo2.hpp"
#include "engine/vector.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"
#include "nolimits/coaster_styles.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser_library.hpp"

#include <cstdint>

namespace nolimits {
void MountainInnovationsRollbobCoasterStyle::add_car_edit_objects(EditObjectMatrixStack* stack, Car const*, std::uint64_t car_index, std::uint64_t) const {
    if (static_cast<std::uint32_t>(car_index) != 1) {
        return;
    }
    for (auto const& line : sketch_lines) {
        stack->add_spatial_line(&line.first, &line.second);
    }
}

void MountainInnovationsRollbobCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

MountainInnovationsRollbobCoasterStyle::~MountainInnovationsRollbobCoasterStyle() = default;

bool MountainInnovationsRollbobCoasterStyle::apply_default_colors(CoasterStyleSettings* settings) const {
    CoasterStyle::apply_default_colors(settings);
    settings->no_paint = true;
    settings->rail_color = 0xff827a7a;
    settings->tie_color = 0xff827a7a;
    settings->main_color = 0xff827a7a;
    settings->support_color = 0xff827a7a;
    settings->car_color = 0xffcbd5d7;
    settings->seat_color = 0xff141714;
    settings->harness_color = 0xff454545;
    settings->gear_color = 0xff7d7d7d;
    settings->accent_color = 0xffda9e00;
    settings->nylon_color = 0xff00a8f9;
    return true;
}

engine::FilePath MountainInnovationsRollbobCoasterStyle::style_file_name() const {
    return engine::FilePath("mi_rollbob/rollbob_style.xml");
}

void MountainInnovationsRollbobCoasterStyle::complete_loading() {
    train_shape.has_chassis_color = false;
}

void MountainInnovationsRollbobCoasterStyle::load_extra_objects() {
    engine::JobState job_state;
    engine::FilePath const sketch_path("base:data/coasterstyles/mi_rollbob/carsketch.lwo");
    auto const sketch_line_present = [this](engine::Vector3<float> const& first, engine::Vector3<float> const& second) {
        for (auto const& existing : sketch_lines) {
            if (existing.first.x == first.x && existing.first.y == first.y && existing.first.z == first.z && existing.second.x == second.x &&
                existing.second.y == second.y && existing.second.z == second.z) {
                return true;
            }
            if (existing.first.x == second.x && existing.first.y == second.y && existing.first.z == second.z && existing.second.x == first.x &&
                existing.second.y == first.y && existing.second.z == first.z) {
                return true;
            }
        }
        return false;
    };
    engine::FilePath path;
    if (sketch_path.text[0] == '/' || sketch_path.protocol_separator() != -1) {
        path.assign(sketch_path);
    } else {
        path.assign(data_folder);
        path.append_path(sketch_path);
    }
    sketch_lines.clear();
    auto const file = engine::open_file(path);
    if (file == nullptr) {
        return;
    }
    engine::lightwave::LoadOptions const options = {.verbose = 0};
    auto const object = options.load_object(&job_state, *file.get());
    if (object == nullptr) {
        return;
    }
    auto const layer_count = static_cast<std::int32_t>(object->layers.size());
    if (layer_count <= 0) {
        return;
    }
    for (std::uint64_t layer_index = 0; layer_index != static_cast<std::uint32_t>(layer_count); ++layer_index) {
        auto const* const layer = object->layers[layer_index].get();
        if (layer == nullptr) {
            continue;
        }
        auto const polygon_list_count = static_cast<std::int32_t>(layer->polygon_lists.size());
        if (polygon_list_count < 1) {
            continue;
        }
        for (std::uint64_t list_index = 0; list_index != static_cast<std::uint32_t>(polygon_list_count); ++list_index) {
            auto const* const polygon_list = layer->polygon_lists[list_index].get();
            if (polygon_list == nullptr) {
                continue;
            }
            auto const polygon_count = static_cast<std::int32_t>(polygon_list->polygons.size());
            if (polygon_count < 1) {
                continue;
            }
            for (std::uint64_t polygon_index = 0; polygon_index != static_cast<std::uint32_t>(polygon_count); ++polygon_index) {
                auto const* const polygon = polygon_list->polygons[polygon_index].get();
                auto const vertex_count = static_cast<std::uint32_t>(polygon->vertex_count);
                if (polygon->vertex_count < 1) {
                    continue;
                }
                auto const& points = polygon_list->points->points;
                auto const* const indices = polygon->vertices.data();
                for (std::uint64_t vertex_index = 0; vertex_index != vertex_count;) {
                    auto const first_point = points[static_cast<std::int64_t>(static_cast<std::int32_t>(indices[vertex_index]))];
                    ++vertex_index;
                    auto const next_index = vertex_index == vertex_count ? 0 : vertex_index;
                    auto const second_point = points[static_cast<std::int64_t>(static_cast<std::int32_t>(indices[next_index]))];
                    engine::Vector3<float> const first = {first_point.x, first_point.y, -first_point.z};
                    engine::Vector3<float> const second = {second_point.x, second_point.y, -second_point.z};
                    if (sketch_line_present(first, second)) {
                        continue;
                    }
                    sketch_lines.push_back({first, second});
                }
            }
        }
    }
}

void MountainInnovationsRollbobCoasterStyle::register_prefabs() const {
    if (loaded == 0) {
        return;
    }
    auto* const library = multi_browser_library_instance.get();
    engine::FilePath group;
    group.text = "Supports/Prefabs";
    engine::FilePath const prefab_path("base:data/coasterstyles/mi_rollbob/prefabs/Rollbob Simple.nl2prefab");
    library->add_permanent_link(group, prefab_path, {}, {});
}

engine::FilePath MountainInnovationsRollbobCoasterStyle::car_modules_file_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 1) {
        return engine::FilePath("car_modules.xml");
    }
    if (car_index != 0) {
        return {};
    }
    return engine::FilePath("zerocar_modules.xml");
}

engine::FilePath MountainInnovationsRollbobCoasterStyle::gear_modules_file_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 0) {
        return engine::FilePath("frontbogie_modules.xml");
    }
    return engine::FilePath("rearbogie_modules.xml");
}
}
