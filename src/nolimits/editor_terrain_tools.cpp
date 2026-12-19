#include "nolimits/editor_tool_input.hpp"

#include "engine/ray.hpp"
#include "engine/ray_intersection.hpp"
#include "engine/vector.hpp"
#include "nolimits/commands/terrain_modify_height_command.hpp"
#include "nolimits/commands/terrain_paint_layer_command.hpp"
#include "nolimits/edit_view.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/park.hpp"
#include "nolimits/terrain.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>

namespace nolimits {
namespace {
constexpr std::size_t PAINT_LAYER_COMMAND_INDEX = 3;
constexpr std::size_t MODIFY_HEIGHT_COMMAND_INDEX = 4;
constexpr std::uint32_t TERRAIN_LAYER_MASK = 1;

}

template <typename Command>
void Editor::install_command(std::size_t index) {
    auto* const created = new Command(park.get());
    pending_commands[index].reset(created);
}

void Editor::terrain_markers_tool(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, bool pressed_event) {
    if (park != nullptr) {
        remember_edit_view(edit_view);
        auto* const terrain = park->terrain.get();
        engine::Vector3<float> origin;
        engine::Vector3<float> direction;
        if (terrain != nullptr && edit_view->pick_ray(static_cast<float>(point->x), static_cast<float>(point->y), origin, direction)) {
            TerrainGridIndex hit = {.x = -1, .z = -1};
            engine::RayIntersection ray(std::numeric_limits<float>::max());
            ray.layer_mask = TERRAIN_LAYER_MASK;
            engine::Ray const cursor_ray = {.origin = origin, .direction = direction};
            if (engine::intersect_scene(&ray, &cursor_ray)) {
                auto const grid_found = terrain->grid_index_at(ray.topmost_object(), &ray.hit_position, &hit);
                if ((static_cast<std::int32_t>(grid_found) & action) == 1) {
                    if (pressed_event) {
                        auto const selected = terrain->is_vertex_selected(&hit);
                        terrain_marker_value = !selected;
                        second_vertex = hit;
                        terrain->set_vertex_selected(hit, !selected);
                        refresh_menu_pending = true;
                        refresh_edit_views();
                        redraw_pending = 1;
                    } else if (hit.x != second_vertex.x || hit.z != second_vertex.z) {
                        second_vertex = hit;
                        terrain->set_vertex_selected(hit, terrain_marker_value);
                        refresh_menu_pending = true;
                        refresh_edit_views();
                        redraw_pending = 1;
                    }
                }
            }
        }
    }
    refresh_panels();
}

void Editor::modify_terrain_markers_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action) {
    if (action != 0) {
        terrain_modify_last_y = point->y;
    }
    auto* const park = this->park.get();
    if (park != nullptr && park->terrain != nullptr) {
        auto* const terrain = park->terrain.get();
        if (action != 0) {
            if (pending_commands[MODIFY_HEIGHT_COMMAND_INDEX] == nullptr) {
                install_command<TerrainModifyHeightCommand>(MODIFY_HEIGHT_COMMAND_INDEX);
            }
            engine::Vector3<float> origin;
            engine::Vector3<float> direction;
            if (edit_view->pick_ray(static_cast<float>(point->x), static_cast<float>(point->y), origin, direction)) {
                TerrainGridIndex hit;
                engine::RayIntersection ray(std::numeric_limits<float>::max());
                ray.layer_mask = TERRAIN_LAYER_MASK;
                engine::Ray const cursor_ray = {.origin = origin, .direction = direction};
                if (engine::intersect_scene(&ray, &cursor_ray)) {
                    if (terrain->grid_index_at(ray.topmost_object(), &ray.hit_position, &hit)) {
                        if (!terrain->is_vertex_selected(&hit)) {
                            terrain_marker_pressed = true;
                            second_vertex = hit;
                            terrain->set_vertex_selected(hit, true);
                            refresh_edit_views();
                            redraw_pending = 1;
                        }
                    }
                }
            }
        } else {
            if (terrain_marker_pressed) {
                terrain_marker_pressed = false;
                terrain->set_vertex_selected(second_vertex, false);
                refresh_edit_views();
                redraw_pending = 1;
            }
            auto* const command = pending_commands[MODIFY_HEIGHT_COMMAND_INDEX].get();
            if (command != nullptr) {
                commit_reference(command);
                pending_commands[MODIFY_HEIGHT_COMMAND_INDEX].reset();
            }
        }
    }
    refresh_panels();
}

void Editor::paint_terrain_layer_tool(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, bool erase) {
    auto* const park = this->park.get();
    if (park == nullptr) {
        return;
    }
    auto* const terrain = park->terrain.get();
    if (terrain == nullptr) {
        return;
    }
    if (action == 0) {
        auto* const command = pending_commands[PAINT_LAYER_COMMAND_INDEX].get();
        if (command == nullptr) {
            return;
        }
        commit_reference(command);
        pending_commands[PAINT_LAYER_COMMAND_INDEX].reset();
        return;
    }
    if (pending_commands[PAINT_LAYER_COMMAND_INDEX] == nullptr) {
        install_command<TerrainPaintLayerCommand>(PAINT_LAYER_COMMAND_INDEX);
    }
    auto absolute_paint = false;
    if (terrain_window != nullptr) {
        auto value = false;
        absolute_paint = terrain_window->get_view_boolean("edit.terrain.paintabsolute.checkbox", &value) && value;
    }
    auto const last_layer = terrain->layer_count - 1;
    auto const limited_layer = terrain_layer_index < last_layer ? terrain_layer_index : last_layer;
    terrain_layer_index = terrain_layer_index > 0 ? limited_layer : 0;
    engine::Vector3<float> origin;
    engine::Vector3<float> direction;
    if (!edit_view->pick_ray(static_cast<float>(point->x), static_cast<float>(point->y), origin, direction)) {
        return;
    }
    engine::RayIntersection ray(std::numeric_limits<float>::max());
    ray.layer_mask = TERRAIN_LAYER_MASK;
    engine::Ray const cursor_ray = {.origin = origin, .direction = direction};
    if (!engine::intersect_scene(&ray, &cursor_ray)) {
        return;
    }
    TerrainGridIndex hit;
    if (!terrain->grid_index_at(ray.topmost_object(), &ray.hit_position, &hit)) {
        return;
    }
    auto const intensity = static_cast<float>(terrain_intensity) / 15.0f;
    static_cast<TerrainPaintLayerCommand*>(pending_commands[PAINT_LAYER_COMMAND_INDEX].get())
        ->paint(hit, terrain_auto_smooth, absolute_paint, terrain_layer_index, terrain_influence_size, erase ? -intensity : intensity);
}

void Editor::paint_terrain_layer_tool_moved(EditView* edit_view, engine::gui::Point const* point) {
    TerrainGridIndex hit = {.x = -1, .z = -1};
    auto* const park = this->park.get();
    if (park != nullptr && park->terrain != nullptr) {
        auto* const terrain = park->terrain.get();
        engine::Vector3<float> origin;
        engine::Vector3<float> direction;
        if (edit_view->pick_ray(static_cast<float>(point->x), static_cast<float>(point->y), origin, direction)) {
            engine::RayIntersection ray(std::numeric_limits<float>::max());
            ray.layer_mask = TERRAIN_LAYER_MASK;
            engine::Ray const cursor_ray = {.origin = origin, .direction = direction};
            if (engine::intersect_scene(&ray, &cursor_ray)) {
                if (!terrain->grid_index_at(ray.topmost_object(), &ray.hit_position, &hit)) {
                    hit = {.x = -1, .z = -1};
                }
            }
        }
    }
    if (hit.x == first_vertex.x && hit.z == first_vertex.z) {
        return;
    }
    first_vertex = hit;
    refresh_edit_views();
    redraw_pending = 1;
    refresh_panels();
}

void Editor::modify_terrain_markers_tool_moved(EditView*, engine::gui::Point const* point, bool option) {
    if (park == nullptr) {
        return;
    }
    auto const amount = point->y - terrain_modify_last_y;
    if (amount == 0) {
        return;
    }
    auto* const command = pending_commands[MODIFY_HEIGHT_COMMAND_INDEX].get();
    if (command != nullptr) {
        static_cast<TerrainModifyHeightCommand*>(command)->modify(amount, terrain_influence_size, terrain_auto_smooth, option);
    }
    terrain_modify_last_y = point->y;
}
}
