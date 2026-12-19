#include "engine/gui/scroll_view.hpp"

#include "engine/bitmap.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_rect_element_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/material_shader.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <initializer_list>

namespace engine::gui {
char const* ScrollView::HorzBackgroundScrollBarElement::skin_class_name() const {
    return "horzScrollbarBackground";
}

char const* ScrollView::VertBackgroundScrollBarElement::skin_class_name() const {
    return "vertScrollbarBackground";
}

char const* ScrollView::CornerScrollBarElement::skin_class_name() const {
    return "scrollbarCorner";
}

char const* ScrollView::HorzScrollBarElement::skin_class_name() const {
    return "horzScrollbar";
}

char const* ScrollView::VertScrollBarElement::skin_class_name() const {
    return "vertScrollbar";
}

char const* ScrollView::ScrollBarButtonLeftElement::skin_class_name() const {
    return "scrollbarButtonLeft";
}

char const* ScrollView::ScrollBarButtonRightElement::skin_class_name() const {
    return "scrollbarButtonRight";
}

char const* ScrollView::ScrollBarButtonUpElement::skin_class_name() const {
    return "scrollbarButtonUp";
}

char const* ScrollView::ScrollBarButtonDownElement::skin_class_name() const {
    return "scrollbarButtonDown";
}

namespace {
constexpr std::int32_t SCROLL_ARROW_STEP = 5;

constexpr float SCROLL_REPEAT_START = -0.4f;

std::int32_t clamped_scroll(std::int32_t position, GUIRectElementObject const& bar, std::int32_t limit) {
    if (position < 0 || !bar.visible) {
        return 0;
    }
    if (position <= limit) {
        return position;
    }
    return limit > 0 ? limit : 0;
}

std::int32_t knob_length(std::int32_t page, std::int32_t content, std::int32_t track) {
    auto const scaled = static_cast<std::int32_t>(std::ceil(static_cast<float>(page) / static_cast<float>(content) * static_cast<float>(track)));
    auto const at_least = scaled > 10 ? scaled : 10;
    return at_least < track ? at_least : track;
}

std::int32_t knob_offset(std::int32_t position, std::int32_t range, std::int32_t free_track) {
    return static_cast<std::int32_t>(static_cast<float>(position) / static_cast<float>(range) * static_cast<float>(free_track));
}

void move_child_origin(View& view, Point const& position) {
    view.set_child_origin({.x = -position.x, .y = -position.y}, false);
}
}

void ScrollView::apply_scroll_change(Point const& previous) {
    if (scroll_position.x == previous.x && scroll_position.y == previous.y) {
        return;
    }
    move_child_origin(*this, scroll_position);
    if (content != nullptr) {
        content->invalidate(&scroll_position, &page_size);
    }
}

ScrollView::~ScrollView() = default;

void ScrollView::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(skin, skin_class, style);
    style->find_size("scrollbarSize", &scrollbar_size, true);
}

bool ScrollView::add_child_view(IntrusivePointer<View> const* child) {
    if (content != nullptr) {
        remove_child_view(content.get());
    }
    auto added = false;
    {
        auto const copy = IntrusivePointer<View>::retained(child->get());
        added = View::add_child_view(&copy);
    }
    if (added) {
        child->get()->set_attachment(Attachment{});
        content = *child;
    }
    layout();
    return added;
}

void ScrollView::layout() {
    if (layout_depth == 2) {
        return;
    }
    ++layout_depth;
    Size extent;
    if (content != nullptr) {
        extent = content->preferred_size;
    }
    content_size = extent;
    auto preferred_width = extent.width;
    auto preferred_height = extent.height;
    auto horizontal = always_horizontal || content_size.width > rect.width;
    auto vertical = always_vertical || rect.height < preferred_height;
    if (vertical && !horizontal) {
        horizontal = content_size.width > rect.width - scrollbar_size.width;
    }
    auto const previous_page_width = page_size.width;
    if (horizontal && !vertical) {
        vertical = rect.height - scrollbar_size.height < preferred_height;
    }
    std::int32_t right_inset = 0;
    if (vertical) {
        right_inset = scrollbar_size.width;
        page_size.width = rect.width - right_inset;
        preferred_width = right_inset + preferred_width;
    } else {
        page_size.width = rect.width;
    }
    auto const previous_position = scroll_position;
    auto const previous_page_height = page_size.height;
    std::int32_t bottom_inset = 0;
    auto corner_shown = false;
    if (horizontal) {
        bottom_inset = scrollbar_size.height;
        page_size.height = rect.height - bottom_inset;
        preferred_height = bottom_inset + preferred_height;
        set_preferred_size(preferred_width, preferred_height);
        if (vertical) {
            auto& area = corner->rect;
            area.x = rect.width - scrollbar_size.width;
            area.y = rect.height - scrollbar_size.height;
            area.width = scrollbar_size.width;
            area.height = scrollbar_size.height;
            corner_shown = true;
        }
    } else {
        page_size.height = rect.height;
        set_preferred_size(preferred_width, preferred_height);
    }
    vertical_bar->visible = vertical;
    vertical_background->visible = vertical;
    up_button->visible = vertical;
    down_button->visible = vertical;
    horizontal_bar->visible = horizontal;
    horizontal_background->visible = horizontal;
    left_button->visible = horizontal;
    right_button->visible = horizontal;
    corner->visible = corner_shown;
    scroll_position.x = clamped_scroll(scroll_position.x, *horizontal_bar, content_size.width - page_size.width);
    update_horizontal_bar();
    scroll_position.y = clamped_scroll(scroll_position.y, *vertical_bar, content_size.height - page_size.height);
    update_vertical_bar();
    set_insets({.top = 0, .left = 0, .bottom = bottom_inset, .right = right_inset});
    if (scroll_position.x != previous_position.x || scroll_position.y != previous_position.y) {
        move_child_origin(*this, scroll_position);
        if (content != nullptr) {
            content->invalidate(&scroll_position, &page_size);
        }
    }
    if (content != nullptr) {
        Rect area{
            .x = 0,
            .y = 0,
            .width = std::max(content_size.width, page_size.width),
            .height = std::max(content_size.height, page_size.height),
        };
        content->set_rect(&area);
        if (page_size.width != previous_page_width || page_size.height != previous_page_height) {
            auto const page = page_size;
            content->page_size_changed(&page);
        }
    }
    invalidate_area(nullptr);
    --layout_depth;
}

bool ScrollView::remove_child_view(View* child) {
    auto const removed = View::remove_child_view(child);
    if (removed && content.get() == child && content != nullptr) {
        content.reset();
    }
    layout();
    return removed;
}

void ScrollView::size_changed(Size const* size) {
    View::size_changed(size);
    if (content == nullptr) {
        content_size = *size;
    }
    layout();
}

void ScrollView::set_always_horizontal(bool always) {
    if (always_horizontal == always) {
        return;
    }
    always_horizontal = always;
    if (horizontal_background->visible == always) {
        return;
    }
    layout();
}

void ScrollView::set_always_vertical(bool always) {
    if (always_vertical == always) {
        return;
    }
    always_vertical = always;
    if (vertical_background->visible == always) {
        return;
    }
    layout();
}

void ScrollView::update_horizontal_bar() {
    if (!horizontal_bar->visible) {
        return;
    }
    auto& background = horizontal_background->rect;
    background.x = 0;
    background.y = rect.height - scrollbar_size.height;
    background.height = scrollbar_size.height;
    auto available = rect.width;
    if (vertical_bar->visible) {
        background.width = rect.width - scrollbar_size.width;
        available = rect.width - scrollbar_size.width;
    } else {
        background.width = rect.width;
    }
    horizontal_track = std::max(available - scrollbar_size.width * 2, 0);
    auto& bar = horizontal_bar->rect;
    bar.y = rect.height - scrollbar_size.height;
    bar.height = scrollbar_size.height;
    auto& left = left_button->rect;
    left.x = 0;
    left.y = bar.y;
    left.width = scrollbar_size.width;
    left.height = scrollbar_size.height;
    auto& right = right_button->rect;
    right.x = scrollbar_size.width + horizontal_track;
    right.y = bar.y;
    right.width = scrollbar_size.width;
    right.height = scrollbar_size.height;
    if (content_size.width < 1 || content_size.width <= page_size.width) {
        bar.width = 0;
        bar.x = 0;
        return;
    }
    bar.width = knob_length(page_size.width, content_size.width, horizontal_track);
    bar.x = knob_offset(scroll_position.x, content_size.width - page_size.width, horizontal_track - bar.width);
    bar.x = bar.x + scrollbar_size.width;
}

void ScrollView::update_vertical_bar() {
    if (!vertical_bar->visible) {
        return;
    }
    auto& background = vertical_background->rect;
    background.x = rect.width - scrollbar_size.width;
    background.y = 0;
    background.width = scrollbar_size.width;
    auto available = rect.height;
    if (horizontal_bar->visible) {
        background.height = rect.height - scrollbar_size.height;
        available = rect.height - scrollbar_size.height;
    } else {
        background.height = rect.height;
    }
    vertical_track = std::max(available - scrollbar_size.height * 2, 0);
    auto& bar = vertical_bar->rect;
    bar.x = rect.width - scrollbar_size.width;
    bar.width = scrollbar_size.width;
    auto& up = up_button->rect;
    up.x = bar.x;
    up.y = 0;
    up.width = scrollbar_size.width;
    up.height = scrollbar_size.height;
    auto& down = down_button->rect;
    down.x = bar.x;
    down.y = scrollbar_size.height + vertical_track;
    down.width = scrollbar_size.width;
    down.height = scrollbar_size.height;
    if (content_size.height < 1 || content_size.height <= page_size.height) {
        bar.height = 0;
        bar.y = 0;
        return;
    }
    bar.height = knob_length(page_size.height, content_size.height, vertical_track);
    bar.y = knob_offset(scroll_position.y, content_size.height - page_size.height, vertical_track - bar.height);
    bar.y = bar.y + scrollbar_size.height;
}

void ScrollView::scroll_to(Point const* target) {
    auto const previous_y = scroll_position.y;
    auto const previous_x = scroll_position.x;
    auto const x = target->x;
    auto const y = target->y;
    if (x != previous_x) {
        scroll_position.x = clamped_scroll(x, *horizontal_bar, content_size.width - page_size.width);
        update_horizontal_bar();
        if (horizontal_bar->visible) {
            invalidate_area(&horizontal_background->rect);
        }
    }
    if (scroll_position.y != y) {
        scroll_position.y = clamped_scroll(y, *vertical_bar, content_size.height - page_size.height);
        update_vertical_bar();
        if (vertical_bar->visible && y != previous_y) {
            invalidate_area(&vertical_background->rect);
        }
    }
    if (scroll_position.x == previous_x && scroll_position.y == previous_y) {
        return;
    }
    move_child_origin(*this, scroll_position);
    if (content != nullptr) {
        content->invalidate(&scroll_position, &page_size);
    }
}

void ScrollView::child_preferred_size_changed(View* child) {
    if (content.get() != child) {
        return;
    }
    layout();
}

void ScrollView::focus_lost(FocusReason) {
    for (auto* bar : std::initializer_list<GUIRectElementObject*>{vertical_bar.get(), horizontal_bar.get()}) {
        if (!bar->focused) {
            continue;
        }
        bar->focused = false;
        if (bar->visible) {
            invalidate_area(&bar->rect);
        }
    }
}

void ScrollView::focus_gained(FocusReason) {
    for (auto* bar : std::initializer_list<GUIRectElementObject*>{vertical_bar.get(), horizontal_bar.get()}) {
        if (bar->focused) {
            continue;
        }
        bar->focused = true;
        if (bar->visible) {
            invalidate_area(&bar->rect);
        }
    }
}

bool ScrollView::accepts_focus() {
    if (!vertical_bar->visible && !horizontal_bar->visible) {
        return false;
    }
    if (content == nullptr) {
        return false;
    }
    auto accepts = true;
    std::function<bool(View* const&)> const visitor = [&accepts, this](View* const& candidate) {
        if (is_focus_candidate(candidate, this)) {
            accepts = false;
            return false;
        }
        return true;
    };
    content->iterate_while(visitor);
    return accepts;
}

bool ScrollView::key_down(KeyCode key, std::int32_t scan_code, KeyAction action) {
    if (content != nullptr && !content->has_focus()) {
        if (content->key_down(key, scan_code, action)) {
            return true;
        }
    }
    if (!keyboard_scrolling) {
        return false;
    }
    if (!vertical_bar->visible && !horizontal_bar->visible) {
        return false;
    }
    auto const step = static_cast<std::int32_t>(scale() * 16.0f);
    auto const page = std::max(page_size.height - step, 0);
    Point target;
    switch (key) {
    case KeyCode::up:
        target = {.x = scroll_position.x, .y = scroll_position.y - step};
        break;
    case KeyCode::down:
        target = {.x = scroll_position.x, .y = scroll_position.y + step};
        break;
    case KeyCode::left:
        target = {.x = scroll_position.x - step, .y = scroll_position.y};
        break;
    case KeyCode::right:
        target = {.x = scroll_position.x + step, .y = scroll_position.y};
        break;
    case KeyCode::page_up:
        target = {.x = scroll_position.x, .y = scroll_position.y - page};
        break;
    case KeyCode::page_down:
        target = {.x = scroll_position.x, .y = scroll_position.y + page};
        break;
    default:
        return false;
    }
    if (action == KeyAction::released) {
        return true;
    }
    scroll_to(&target);
    return true;
}

bool ScrollView::navigate(NavigationEvent const* event) {
    switch (event->command) {
    case NavigationCommand::up:
    case NavigationCommand::down: {
        if (event->pressed == NavigationPressState::released) {
            return true;
        }
        auto const x = scroll_position.x;
        auto const y = static_cast<float>(scroll_position.y);
        auto const distance = event->command == NavigationCommand::up ? -50.0f : 50.0f;
        Point target{.x = x, .y = static_cast<std::int32_t>(scale() * distance + y)};
        scroll_to(&target);
        return true;
    }
    case NavigationCommand::stick: {
        if (!event->stick_active) {
            return false;
        }
        auto const strength = event->magnitude * event->magnitude;
        auto const amount = strength * scale() * 50.0f;
        auto const dx = static_cast<std::int32_t>(event->direction_x * amount);
        auto const dy = static_cast<std::int32_t>(amount * -event->direction_y);
        if ((dx | dy) == 0) {
            return true;
        }
        Point target{.x = scroll_position.x + dx, .y = scroll_position.y + dy};
        scroll_to(&target);
        return true;
    }
    default:
        return false;
    }
}

bool ScrollView::mouse_moved(Point const* position) {
    auto const& point = *position;
    View::mouse_moved(position);
    auto const previous = scroll_position;
    if (vertical_bar->pressed) {
        auto position = previous.y;
        if (vertical_track >= 1) {
            auto const delta = point.y - vertical_drag_offset - vertical_bar->rect.y;
            auto const ratio = static_cast<float>(content_size.height) / static_cast<float>(vertical_track);
            position = static_cast<std::int32_t>(static_cast<float>(delta) * ratio + static_cast<float>(previous.y));
        }
        scroll_position.y = clamped_scroll(position, *vertical_bar, content_size.height - page_size.height);
        update_vertical_bar();
        apply_scroll_change(previous);
        invalidate_area(&vertical_background->rect);
    } else if (horizontal_bar->pressed) {
        auto position = previous.x;
        if (horizontal_track >= 1) {
            auto const delta = point.x - horizontal_drag_offset - horizontal_bar->rect.x;
            auto const ratio = static_cast<float>(content_size.width) / static_cast<float>(horizontal_track);
            position = static_cast<std::int32_t>(static_cast<float>(delta) * ratio + static_cast<float>(previous.x));
        }
        scroll_position.x = clamped_scroll(position, *horizontal_bar, content_size.width - page_size.width);
        update_horizontal_bar();
        apply_scroll_change(previous);
        invalidate_area(&horizontal_background->rect);
    }
    last_pointer = point;
    return true;
}

Vector2<float> ScrollView::wheel_distance(Vector2<float> const& delta) const {
    return {.x = delta.x * wheel_scale.x, .y = delta.y * wheel_scale.y};
}

float ScrollView::smoothing_blend(float seconds) {
    return smoothing_time > 0.0f ? 1.0f - std::exp(-seconds / smoothing_time) : 1.0f;
}

void ScrollView::sync_smoothed_scroll() {
    if (std::lround(smoothed_scroll.x) == scroll_position.x && std::lround(smoothed_scroll.y) == scroll_position.y) {
        return;
    }
    smoothed_scroll = {.x = static_cast<float>(scroll_position.x), .y = static_cast<float>(scroll_position.y)};
    scroll_target = smoothed_scroll;
}

void ScrollView::advance_smoothed_scroll(float seconds) {
    sync_smoothed_scroll();
    if (smoothed_scroll.x == scroll_target.x && smoothed_scroll.y == scroll_target.y) {
        return;
    }
    auto const blend = smoothing_blend(seconds);
    smoothed_scroll = {.x = smoothed_scroll.x + (scroll_target.x - smoothed_scroll.x) * blend,
                       .y = smoothed_scroll.y + (scroll_target.y - smoothed_scroll.y) * blend};
    if (std::fabs(scroll_target.x - smoothed_scroll.x) < SETTLED_SCROLL_DISTANCE && std::fabs(scroll_target.y - smoothed_scroll.y) < SETTLED_SCROLL_DISTANCE) {
        smoothed_scroll = scroll_target;
    }
    auto const previous = scroll_position;
    scroll_position = {.x = static_cast<std::int32_t>(std::lround(smoothed_scroll.x)), .y = static_cast<std::int32_t>(std::lround(smoothed_scroll.y))};
    if (scroll_position.x != previous.x) {
        update_horizontal_bar();
        invalidate_area(&horizontal_background->rect);
    }
    if (scroll_position.y != previous.y) {
        update_vertical_bar();
        invalidate_area(&vertical_background->rect);
    }
    apply_scroll_change(previous);
}

bool ScrollView::mouse_wheel(WheelMotion const* motion) {
    sync_smoothed_scroll();
    auto const distance = wheel_distance(motion->delta);
    auto const horizontal_limit = horizontal_bar->visible ? static_cast<float>(std::max(content_size.width - page_size.width, 0)) : 0.0f;
    auto const vertical_limit = vertical_bar->visible ? static_cast<float>(std::max(content_size.height - page_size.height, 0)) : 0.0f;
    scroll_target = {.x = std::clamp(scroll_target.x - distance.x, 0.0f, horizontal_limit),
                     .y = std::clamp(scroll_target.y - distance.y, 0.0f, vertical_limit)};
    advance_smoothed_scroll(0.0f);
    return true;
}

void ScrollView::update(std::int32_t, float delta) {
    advance_smoothed_scroll(delta);
    auto const& horizontal_area = horizontal_background->rect;
    auto const& vertical_area = vertical_background->rect;
    auto const& horizontal_thumb = horizontal_bar->rect;
    auto const& vertical_thumb = vertical_bar->rect;
    auto horizontal_step = 0;
    if (right_button->pressed) {
        horizontal_step = SCROLL_ARROW_STEP;
    } else if (page_right_pressed && horizontal_area.contains(last_pointer) && last_pointer.x < right_button->rect.x &&
               last_pointer.x >= horizontal_thumb.x + horizontal_thumb.width) {
        horizontal_step = page_size.width;
    }
    if (left_button->pressed) {
        horizontal_step -= SCROLL_ARROW_STEP;
    } else if (page_left_pressed && horizontal_area.contains(last_pointer) && last_pointer.x < horizontal_thumb.x &&
               last_pointer.x >= left_button->rect.width) {
        horizontal_step -= page_size.width;
    }
    auto vertical_step = 0;
    if (up_button->pressed) {
        vertical_step = -SCROLL_ARROW_STEP;
    } else if (page_up_pressed && vertical_area.contains(last_pointer) && last_pointer.y < vertical_thumb.y &&
               last_pointer.y >= up_button->rect.height) {
        vertical_step = -page_size.height;
    }
    if (down_button->pressed) {
        vertical_step += SCROLL_ARROW_STEP;
    } else if (page_down_pressed && vertical_area.contains(last_pointer) && last_pointer.y < down_button->rect.x &&
               last_pointer.y >= vertical_thumb.y + vertical_thumb.height) {
        vertical_step += page_size.height;
    }
    if ((horizontal_step | vertical_step) == 0) {
        return;
    }
    repeat_delay = repeat_delay + delta;
    if (!(repeat_delay >= 0.05f)) {
        return;
    }
    repeat_delay = 0.0f;
    auto const previous = scroll_position;
    scroll_position.x = horizontal_step + previous.x;
    scroll_position.y = vertical_step + previous.y;
    if (horizontal_step != 0) {
        scroll_position.x = clamped_scroll(scroll_position.x, *horizontal_bar, content_size.width - page_size.width);
        update_horizontal_bar();
        invalidate_area(&horizontal_background->rect);
    }
    if (vertical_step != 0) {
        scroll_position.y = clamped_scroll(scroll_position.y, *vertical_bar, content_size.height - page_size.height);
        update_vertical_bar();
        invalidate_area(&vertical_background->rect);
    }
    apply_scroll_change(previous);
}

bool ScrollView::mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const*) {
    auto vertical_pressed = false;
    auto horizontal_pressed = false;
    if (button == MouseButton::left && !down) {
        for (auto* element : std::initializer_list<GUIRectElementObject*>{up_button.get(), down_button.get(), left_button.get(), right_button.get()}) {
            if (element->pressed) {
                element->pressed = false;
                invalidate_area(&element->rect);
            }
        }
        page_up_pressed = false;
        page_down_pressed = false;
        page_left_pressed = false;
        page_right_pressed = false;
    } else if (button == MouseButton::left) {
        auto const previous = scroll_position;
        auto const press_arrow = [&](GUIRectElementObject& arrow) {
            arrow.pressed = true;
            repeat_delay = SCROLL_REPEAT_START;
        };
        auto const press_page = [&](bool& page_pressed) {
            page_pressed = true;
            repeat_delay = SCROLL_REPEAT_START;
        };
        auto& vertical = *vertical_bar;
        if (vertical.visible && vertical_background->rect.contains(*point)) {
            auto update_bar = true;
            if (point->x >= vertical.rect.x && point->x < vertical.rect.x + vertical.rect.width) {
                auto const limit = content_size.height - page_size.height;
                if (point->y < up_button->rect.height) {
                    press_arrow((*up_button));
                    scroll_position.y = clamped_scroll(previous.y - SCROLL_ARROW_STEP, vertical, limit);
                } else if (point->y > down_button->rect.y) {
                    press_arrow((*down_button));
                    scroll_position.y = clamped_scroll(previous.y + SCROLL_ARROW_STEP, vertical, limit);
                } else if (point->y < vertical.rect.y) {
                    press_page(page_up_pressed);
                    auto const position = previous.y - page_size.height;
                    scroll_position.y = position;
                    if (position < 0) {
                        scroll_position.y = 0;
                    } else if (content_size.height < previous.y) {
                        scroll_position.y = std::max(limit, 0);
                    }
                } else if (point->y < vertical.rect.y + vertical.rect.height) {
                    vertical_drag_offset = point->y - vertical.rect.y;
                    vertical_pressed = true;
                    update_bar = false;
                } else {
                    press_page(page_down_pressed);
                    scroll_position.y = clamped_scroll(page_size.height + previous.y, vertical, limit);
                }
            } else {
                update_bar = false;
            }
            if (update_bar) {
                update_vertical_bar();
            }
            apply_scroll_change(previous);
            invalidate_area(&vertical_background->rect);
        }
        auto& horizontal = *horizontal_bar;
        if (horizontal.visible && horizontal_background->rect.contains(*point)) {
            auto update_bar = true;
            auto const limit = content_size.width - page_size.width;
            if (point->x < left_button->rect.width) {
                press_arrow((*left_button));
                scroll_position.x = clamped_scroll(previous.x - SCROLL_ARROW_STEP, horizontal, limit);
            } else if (point->x > right_button->rect.x) {
                press_arrow((*right_button));
                scroll_position.x = clamped_scroll(previous.x + SCROLL_ARROW_STEP, horizontal, limit);
            } else if (point->x < horizontal.rect.x) {
                press_page(page_left_pressed);
                auto const position = previous.x - page_size.width;
                scroll_position.x = position;
                if (position < 0) {
                    scroll_position.x = 0;
                } else if (content_size.width < previous.x) {
                    scroll_position.x = std::max(limit, 0);
                }
            } else if (point->x < horizontal.rect.x + horizontal.rect.width) {
                update_bar = false;
                if (point->y >= horizontal.rect.y && point->y < horizontal.rect.y + horizontal.rect.height) {
                    horizontal_drag_offset = point->x - horizontal.rect.x;
                    horizontal_pressed = true;
                }
            } else {
                press_page(page_right_pressed);
                scroll_position.x = clamped_scroll(page_size.width + previous.x, horizontal, limit);
            }
            if (update_bar) {
                update_horizontal_bar();
            }
            apply_scroll_change(previous);
            invalidate_area(&horizontal_background->rect);
        }
    }
    if (vertical_bar->pressed != vertical_pressed) {
        vertical_bar->pressed = vertical_pressed;
        invalidate_area(&vertical_bar->rect);
    }
    if (horizontal_bar->pressed != horizontal_pressed) {
        horizontal_bar->pressed = horizontal_pressed;
        invalidate_area(&horizontal_bar->rect);
    }
    return true;
}

namespace {
template <typename Element>
void install_scroll_element(ScrollView* scroll, IntrusivePointer<Element>& slot) {
    auto* element = new Element();
    element->apply_current_skin();
    slot.reset(element);
    scroll->add_element(slot.get());
}
}

ScrollView::ScrollView() {
    install_scroll_element(this, horizontal_background);
    install_scroll_element(this, vertical_background);
    install_scroll_element(this, corner);
    install_scroll_element(this, horizontal_bar);
    install_scroll_element(this, vertical_bar);
    install_scroll_element(this, left_button);
    install_scroll_element(this, right_button);
    install_scroll_element(this, up_button);
    install_scroll_element(this, down_button);
    horizontal_bar->visible = false;
    vertical_bar->visible = false;
    corner->visible = false;
    left_button->visible = false;
    right_button->visible = false;
    up_button->visible = false;
    down_button->visible = false;
    horizontal_background->visible = false;
    vertical_background->visible = false;
    flags &= ~static_cast<std::uint32_t>(ViewFlag::focusable);
    apply_current_skin();
    set_animated(true);
}

char const* ScrollView::skin_class_name() const {
    return "scrollView";
}

ScrollView* ScrollView::as_scroll_view() {
    return this;
}
}
