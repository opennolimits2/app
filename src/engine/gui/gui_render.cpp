#include "engine/gui/gui.hpp"
#include "engine/gui/gui_batch_registry.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_parameters.hpp"
#include "engine/gui/gui_pointer_state.hpp"
#include "engine/gui/gui_sorting.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/gui/texture_glyph.hpp"
#include "engine/gui/window_draw_item_depth_less.hpp"
#include "engine/gui/window_list_snapshot.hpp"
#include "engine/gui/window_zoom_progress_less.hpp"
#include "engine/intersection.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace engine::gui {
namespace {
constexpr std::array<CursorShape, 6> CURSOR_SHAPES = {CursorShape::resize_horizontal,          CursorShape::resize_vertical,
                                                      CursorShape::resize_northwest_southeast, CursorShape::resize_northeast_southwest,
                                                      CursorShape::none,                       CursorShape::hand};
constexpr std::int32_t mouse_input_mode = 1;
constexpr std::int32_t first_controller_input_mode = 2;
constexpr std::int32_t CONTROLLER_INPUT_MODE_COUNT = 2;
constexpr std::int32_t head_pointer_input_mode = 2;
constexpr std::int32_t pointer_disabled_input_mode = 4;
constexpr float WINDOW_DEPTH_STEP = -0.1f;
constexpr float FALLBACK_DEPTH = -2.2f;
constexpr float CYLINDER_RADIUS = 2.2f;
constexpr float CYLINDER_RAY_REACH = 10.0f;

struct PointerHit {
    Point pixel;
    Vector2<float> position;
    float depth = 0.0f;
};

struct PointerRay {
    Vector3<float> origin;
    Vector3<float> direction;
    float fixed_depth = 0.0f;
    bool locked = false;
    HeadMountedPointerMode pointer_mode = HeadMountedPointerMode::inactive;
};

CursorCapture capture_pointer() {
    CursorCapture capture;
    Renderer::instance()->get_cursor_capture(&capture);
    return capture;
}

Vector2<float> viewport_ratios() {
    auto const& viewport = viewport_storage();
    auto const& screen = screen_size_storage();
    auto horizontal = 1.0f;
    if (viewport.width >= 1) {
        horizontal = static_cast<float>(screen.width) / static_cast<float>(viewport.width);
    }
    auto vertical = 1.0f;
    if (viewport.height >= 1) {
        vertical = static_cast<float>(screen.height) / static_cast<float>(viewport.height);
    }
    return {.x = horizontal, .y = vertical};
}

Vector3<float> head_translation(HeadMountedGuiState const& head_mounted) {
    auto const& rows = head_mounted.transforms[0].rows;
    return {.x = rows[0][3], .y = rows[1][3], .z = rows[2][3]};
}

float cylinder_extent(GuiRenderer const& gui_renderer, float depth) {
    auto const center_y = gui_renderer.cylinder_center.y;
    auto const scale = gui_renderer.cylinder_angular_scale;
    auto const top = (0.0f - center_y) * scale * depth;
    auto const bottom = scale * ((center_y + center_y) - center_y) * depth;
    auto const top_extent = std::fabs(top);
    auto const bottom_extent = std::fabs(bottom);
    auto const extent = top_extent < bottom_extent ? bottom_extent : top_extent;
    return extent + extent;
}

}

void GuiState::add_cursor_item(float x, float y, float depth) {
    auto const index = static_cast<std::uint32_t>(mouse_cursor_shape()) - static_cast<std::uint32_t>(SystemCursorType::horizontal_resize);
    auto shape = CursorShape::arrow;
    if (index < CURSOR_SHAPES.size() && CURSOR_SHAPES[index] != CursorShape::none) {
        shape = CURSOR_SHAPES[index];
    } else if (head_mounted != nullptr && head_mounted->active == HeadMountedPointerMode::controller) {
        shape = CursorShape::virtual_reality_dot;
    }
    draw_items.push_back({.window = nullptr, .cursor = shape, .position = {.x = x, .y = y}, .depth = depth});
}

namespace {

void record_pointer_hit(HeadMountedGuiState& head_mounted, PointerHit const& hit, PointerRay const& ray, Vector3<float> const& point) {
    head_mounted.pending_layout.size = {.width = hit.pixel.x, .height = hit.pixel.y};
    head_mounted.pending_layout.scale_x = hit.position.x;
    head_mounted.pending_layout.scale_y = hit.position.y;
    head_mounted.pending_layout.depth = hit.depth;
    head_mounted.pending_layout_valid = true;
    head_mounted.pointer_origin = ray.origin;
    head_mounted.pointer_hit_point = point;
    head_mounted.active = ray.pointer_mode;
}

bool hit_window(GuiRenderer const& gui_renderer, Window* window, PointerRay const& ray, Size const& screen, IntrusivePointer<SystemCursor>& cursor,
                HeadMountedGuiState& head_mounted) {
    if (!window->shown || window->fading_out || has_flag(window->style, WindowStyle::hidden_from_pointer)) {
        return false;
    }
    auto const depth = window->zoom_progress;
    if (ray.locked && !(depth == ray.fixed_depth)) {
        return false;
    }
    auto const magnitude = std::fabs(depth);
    auto const negative = -magnitude;
    Vector3<float> point;
    if (!intersect_gui_cylinder(depth, cylinder_extent(gui_renderer, negative), &ray.origin, &ray.direction, &point)) {
        return false;
    }
    if (horizontal_length(point) < magnitude * 0.95f) {
        return false;
    }
    auto const angle = std::atan2(point.x, std::fabs(point.z));
    auto const u = angle / gui_renderer.cylinder_angular_scale + gui_renderer.cylinder_center.x;
    auto const v = gui_renderer.cylinder_center.y + point.y / negative / gui_renderer.cylinder_angular_scale;
    PointerHit const hit = {.pixel = {.x = static_cast<std::int32_t>(std::floor(u)), .y = static_cast<std::int32_t>(std::floor(v))},
                            .position = {.x = u, .y = v},
                            .depth = depth};
    if (!ray.locked && (hit.pixel.x < 0 || hit.pixel.y < 0 || hit.pixel.x >= screen.width || hit.pixel.y >= screen.height)) {
        return false;
    }
    Vector2<double> const screen_point = {.x = static_cast<double>(hit.pixel.x), .y = static_cast<double>(hit.pixel.y)};
    auto const local = window->screen_to_window(&screen_point);
    if (!ray.locked) {
        auto const local_x = static_cast<std::int32_t>(local.x);
        if (local_x < 0) {
            return false;
        }
        auto const local_y = static_cast<std::int32_t>(local.y);
        if (local_y < 0 || window->rect.width <= local_x || window->rect.height <= local_y) {
            return false;
        }
        if (!window->probe_pointer_target(&hit.pixel, &cursor)) {
            return false;
        }
    }
    record_pointer_hit(head_mounted, hit, ray, point);
    return true;
}

void hit_fallback_cylinder(GuiRenderer const& gui_renderer, PointerRay const& ray, Size const& screen, HeadMountedGuiState& head_mounted) {
    Vector3<float> point;
    if (!intersect_gui_cylinder(FALLBACK_DEPTH, cylinder_extent(gui_renderer, FALLBACK_DEPTH), &ray.origin, &ray.direction, &point)) {
        return;
    }
    if (horizontal_length(point) < 2.09f) {
        return;
    }
    auto const angle = std::atan2(point.x, std::fabs(point.z));
    auto const u = angle / gui_renderer.cylinder_angular_scale + gui_renderer.cylinder_center.x;
    auto const pixel_x = static_cast<std::int32_t>(std::floor(u));
    if (pixel_x < 0) {
        return;
    }
    auto const v = gui_renderer.cylinder_center.y + point.y / FALLBACK_DEPTH / gui_renderer.cylinder_angular_scale;
    auto const pixel_y = static_cast<std::int32_t>(std::floor(v));
    if (pixel_y < 0 || pixel_x >= screen.width || pixel_y >= screen.height) {
        return;
    }
    record_pointer_hit(head_mounted, {.pixel = {.x = pixel_x, .y = pixel_y}, .position = {.x = u, .y = v}, .depth = FALLBACK_DEPTH}, ray, point);
}

bool mouse_pointer_ray(GuiRenderer const& gui_renderer, HeadMountedGuiState& head_mounted, PointerRay& ray) {
    auto const capture = capture_pointer();
    auto const pressed = capture.primary_pressed || capture.tertiary_pressed || capture.secondary_pressed;
    if (pressed && head_mounted.pending_layout_valid) {
        ray.fixed_depth = head_mounted.pending_layout.depth;
        ray.locked = true;
    }
    auto const& viewport = viewport_storage();
    auto const ratios = viewport_ratios();
    auto const scaled_x = ratios.x * static_cast<float>(capture.position.x - viewport.x);
    auto const scaled_y = ratios.y * static_cast<float>(capture.position.y - viewport.y);
    auto const scale = gui_renderer.cylinder_angular_scale;
    auto const angle = (static_cast<float>(static_cast<std::int32_t>(scaled_x)) - gui_renderer.cylinder_center.x) * scale;
    auto const target_x = std::sin(angle) * CYLINDER_RADIUS;
    auto const target_z = std::cos(angle) * -CYLINDER_RADIUS;
    auto const target_y = scale * (static_cast<float>(static_cast<std::int32_t>(scaled_y)) - gui_renderer.cylinder_center.y) * -CYLINDER_RADIUS;
    ray.origin = head_translation(head_mounted);
    auto const delta_x = target_x - ray.origin.x;
    auto const delta_y = target_y - ray.origin.y;
    auto const delta_z = target_z - ray.origin.z;
    auto const length = std::sqrt(delta_z * delta_z + (delta_x * delta_x + delta_y * delta_y));
    if (length < 0x1p-22f) {
        ray.direction = {};
    } else {
        auto const inverse = 1.0f / length;
        ray.direction = {.x = delta_x * inverse, .y = delta_y * inverse, .z = delta_z * inverse};
    }
    ray.pointer_mode = HeadMountedPointerMode::mouse;
    return true;
}

bool controller_pointer_ray(HeadMountedGuiState& head_mounted, PointerRay& ray) {
    if (mouse_tracking()) {
        ray.origin = tracked_pointer_origin();
        ray.direction = tracked_pointer_direction();
    } else if (head_mounted_gui_input_active) {
        auto const& rows = head_mounted.transforms[0].rows;
        ray.origin = head_translation(head_mounted);
        ray.direction = {.x = -rows[0][2], .y = -rows[1][2], .z = -rows[2][2]};
    } else {
        head_mounted.pending_layout_valid = false;
        return false;
    }
    if ((head_mounted.primary_pressed || head_mounted.secondary_pressed) && head_mounted.pending_layout_valid) {
        ray.fixed_depth = head_mounted.pending_layout.depth;
        ray.locked = true;
    }
    ray.pointer_mode = HeadMountedPointerMode::controller;
    return true;
}

void update_head_mounted_pointer(GuiRenderer const& gui_renderer, HeadMountedGuiState& head_mounted) {
    IntrusivePointer<SystemCursor> cursor;
    PointerRay ray;
    auto const has_ray = head_mounted.active == HeadMountedPointerMode::mouse ? mouse_pointer_ray(gui_renderer, head_mounted, ray)
                                                                   : controller_pointer_ray(head_mounted, ray);
    if (!has_ray) {
        return;
    }
    head_mounted.pending_layout_valid = false;
    if (mouse_mode_storage == pointer_disabled_input_mode) {
        return;
    }
    auto snapshot = GuiState::instance()->window_list_snapshot();
    auto& list = *snapshot.list;
    std::sort(list.begin(), list.end(), WindowZoomProgressLess{});
    auto const screen = screen_size_storage();
    for (auto const& entry : list) {
        if (hit_window(gui_renderer, entry.get(), ray, screen, cursor, head_mounted)) {
            return;
        }
    }
    if (mouse_mode_storage == head_pointer_input_mode) {
        hit_fallback_cylinder(gui_renderer, ray, screen, head_mounted);
    }
}

}

void GuiState::draw_windows(GuiRenderer* gui_renderer, Graphics* canvas, GuiRenderParameters const* parameters) {
    auto snapshot = window_list_snapshot();
    auto const& list = *snapshot.list;
    auto const head_mounted_view = head_mounted != nullptr && !parameters->mirrors_head_mounted;
    if (head_mounted_view) {
        if (parameters->has_transforms) {
            auto inverse = parameters->head_transform;
            auto const head = parameters->head_transform;
            head.invert_affine_into(inverse);
            auto const view = parameters->view_transform;
            head_mounted->transforms[0] = view * inverse;
            head_mounted->transforms[1] = parameters->head_transform;
            head_mounted->transforms[2] = parameters->view_transform;
        }
        if (!list.empty()) {
            float depth = -1.1f;
            for (auto entry = list.end(); entry != list.begin();) {
                auto* window = (--entry)->get();
                if (!window->requests_repaint) {
                    continue;
                }
                if (window->uses_fixed_depth) {
                    window->zoom_target = window->fixed_depth;
                    continue;
                }
                if (has_flag(window->style, WindowStyle::base_window)) {
                    window->zoom_target = depth;
                    depth = depth + WINDOW_DEPTH_STEP;
                }
            }
            for (auto entry = list.end(); entry != list.begin();) {
                auto* window = (--entry)->get();
                if (!window->requests_repaint || window->uses_fixed_depth || has_flag(window->style, WindowStyle::base_window)) {
                    continue;
                }
                if (has_flag(window->style, WindowStyle::tooltip)) {
                    window->zoom_target = -0.93f;
                    continue;
                }
                window->zoom_target = depth;
                depth = depth + WINDOW_DEPTH_STEP;
            }
        }
    }
    draw_items.clear();
    for (auto const& entry : list) {
        if (entry->requests_repaint) {
            draw_items.push_back({.window = entry.get(), .cursor = CursorShape::none, .depth = entry->zoom_progress});
        }
    }
    auto const input_mode = static_cast<std::int32_t>(mouse_mode_storage);
    auto cursor_requested = false;
    if (static_cast<std::uint32_t>(input_mode - first_controller_input_mode) < CONTROLLER_INPUT_MODE_COUNT) {
        cursor_requested = true;
    } else if (input_mode == mouse_input_mode) {
        auto* engine_renderer = Renderer::instance();
        cursor_requested = engine_renderer->get_cursor_hide_count() <= 1 && engine_renderer->get_boolean(RendererBoolean::application_active);
    }
    if (cursor_requested) {
        if (!head_mounted_view) {
            GuiPointerState pointer;
            pointer.read();
            add_cursor_item(static_cast<float>(pointer.position.x), static_cast<float>(pointer.position.y), 0.0f);
        } else {
            if (parameters->has_transforms) {
                update_head_mounted_pointer(*gui_renderer, *head_mounted);
            }
            if (head_mounted->pending_layout_valid && head_mounted->active != HeadMountedPointerMode::inactive) {
                add_cursor_item(head_mounted->pending_layout.scale_x, head_mounted->pending_layout.scale_y, head_mounted->pending_layout.depth + 0.02f);
            }
        }
    }
    if (head_mounted_view) {
        std::sort(draw_items.begin(), draw_items.end(), WindowDrawItemDepthLess{});
    }
    auto* item = draw_items.data();
    auto* const last = item + draw_items.size();
    for (; item != last; ++item) {
        if (item->window != nullptr) {
            draw_window_item(gui_renderer, canvas, item->window);
        } else if (item->cursor != CursorShape::none) {
            draw_cursor(gui_renderer, item->cursor, &item->position, item->depth);
        }
    }
    batch_registry->render(gui_renderer);
}

bool intersect_gui_cylinder(float depth, float extent, Vector3<float> const* origin, Vector3<float> const* direction, Vector3<float>* hit) {
    Vector3<float> const axis_origin = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    Vector3<float> const axis_direction = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    auto const magnitude = std::fabs(depth);
    auto const planar_distance = horizontal_length(*origin);
    Vector3<float> ray_origin;
    Vector3<float> ray_direction;
    if (planar_distance > magnitude) {
        ray_origin = *origin;
        ray_direction = *direction;
    } else {
        auto const reach_z = direction->z * CYLINDER_RAY_REACH;
        auto const reach_x = CYLINDER_RAY_REACH * direction->x;
        auto const reach_y = CYLINDER_RAY_REACH * direction->y;
        ray_origin = {.x = origin->x + reach_x, .y = reach_y + origin->y, .z = origin->z + reach_z};
        ray_direction = {.x = -direction->x, .y = -direction->y, .z = -direction->z};
    }
    Vector3<float> hits[2];
    auto const count = intersect_line_cylinder(magnitude, extent, &ray_origin, &ray_direction, &axis_origin, &axis_direction, hits);
    if (count == 1) {
        *hit = hits[0];
        return true;
    }
    if (count != 2) {
        return false;
    }
    auto const first_y = ray_origin.y - hits[0].y;
    auto const first_squared_y = first_y * first_y;
    auto const first_x = ray_origin.x - hits[0].x;
    auto const first_partial = first_x * first_x + first_squared_y;
    auto const first_z = ray_origin.z - hits[0].z;
    auto const first_distance = first_z * first_z + first_partial;
    auto const second_y = ray_origin.y - hits[1].y;
    auto const second_x = ray_origin.x - hits[1].x;
    auto const second_z = ray_origin.z - hits[1].z;
    auto const second_squared_y = second_y * second_y;
    auto const second_partial = second_x * second_x + second_squared_y;
    auto const second_distance = second_z * second_z + second_partial;
    auto const* chosen = &hits[0];
    if (planar_distance > magnitude) {
        if (second_distance > first_distance) {
            chosen = &hits[1];
        }
    } else if (second_distance < first_distance) {
        chosen = &hits[1];
    }
    *hit = *chosen;
    return true;
}

void render(RendererContext* context, GuiRenderParameters const* parameters, bool overlay) {
    if (auto* state = GuiState::instance(); state != nullptr) {
        state->render(context, parameters, overlay);
    }
}

void GuiPointerState::read() {
    auto const capture = capture_pointer();
    auto* current = GuiState::instance();
    auto* head_mounted = current != nullptr ? current->head_mounted.get() : nullptr;
    if (head_mounted == nullptr) {
        auto const& viewport = viewport_storage();
        auto const ratios = viewport_ratios();
        position = {.x = static_cast<std::int32_t>(ratios.x * static_cast<float>(capture.position.x - viewport.x)),
                    .y = static_cast<std::int32_t>(ratios.y * static_cast<float>(capture.position.y - viewport.y))};
        depth = 0.0f;
        primary_pressed = capture.primary_pressed;
        secondary_pressed = capture.secondary_pressed;
        tertiary_pressed = capture.tertiary_pressed;
        return;
    }
    position = {.x = head_mounted->layout.size.width, .y = head_mounted->layout.size.height};
    depth = head_mounted->layout.depth;
    if (head_mounted->active != HeadMountedPointerMode::controller) {
        primary_pressed = capture.primary_pressed;
        secondary_pressed = capture.secondary_pressed;
        tertiary_pressed = capture.tertiary_pressed;
        return;
    }
    primary_pressed = head_mounted->primary_pressed || capture.primary_pressed;
    secondary_pressed = head_mounted->secondary_pressed || capture.secondary_pressed;
    tertiary_pressed = capture.tertiary_pressed;
}
}
