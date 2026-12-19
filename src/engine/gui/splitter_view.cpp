#include "engine/gui/splitter_view.hpp"

#include "engine/bitmap.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/log_function.hpp"
#include "engine/material_shader.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>

namespace engine::gui {
char const* SplitterView::VertSplitterBar::skin_class_name() const {
    return "vertSplitter";
}

char const* SplitterView::HorzSplitterBar::skin_class_name() const {
    return "horzSplitter";
}

char const* SplitterView::CenterSplitterKnob::skin_class_name() const {
    switch (position) {
    case SplitterKnobPosition::left_center:
        return "splitterLeftCenter";
    case SplitterKnobPosition::bottom_center:
        return "splitterBottomCenter";
    case SplitterKnobPosition::right_center:
        return "splitterRightCenter";
    case SplitterKnobPosition::quad_center:
        return "splitterQuadCenter";
    default:
        return "splitterTopCenter";
    }
}

namespace {
constexpr std::array<std::int32_t, 7> PANES_BY_MODE = {2, 2, 3, 3, 3, 3, 4};

constexpr std::int32_t MINIMUM_SPLIT_POSITION = 7;

constexpr std::int32_t SPLIT_END_MARGIN = 8;

constexpr std::int32_t MAXIMUM_PANES = 4;

std::int32_t clamped_split_position(std::int32_t position, std::int32_t extent) {
    if (position < MINIMUM_SPLIT_POSITION) {
        return MINIMUM_SPLIT_POSITION;
    }
    return std::min(extent - SPLIT_END_MARGIN, position);
}
}

void SplitterView::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(skin, skin_class, style);
    style->find_size("splitterSize", &splitter_size, true);
}

std::int32_t SplitterView::pane_count() const {
    auto const index = static_cast<std::uint32_t>(mode) - 1;
    if (index > 6) {
        return 1;
    }
    return PANES_BY_MODE[index];
}

void SplitterView::size_changed(Size const* size) {
    split_position = {
        .x = static_cast<std::int32_t>(split_fraction_x * static_cast<float>(size->width)),
        .y = static_cast<std::int32_t>(split_fraction_y * static_cast<float>(size->height)),
    };
    View::size_changed(size);
    layout();
}

void SplitterView::pane_rect(std::int32_t index, Rect* area) const {
    auto const width = rect.width;
    auto const height = rect.height;
    *area = {};
    if (mode == SplitterMode::single || mode > SplitterMode::quad) {
        area->width = width;
        area->height = height;
        return;
    }
    auto const bar_left = split_position.x - splitter_size.width / 2;
    auto const bar_right = bar_left + splitter_size.width;
    auto const bar_top = split_position.y - splitter_size.height / 2;
    auto const bar_bottom = bar_top + splitter_size.height;
    Rect const left = {.x = 0, .y = 0, .width = bar_left, .height = height};
    Rect const right = {.x = bar_right, .y = 0, .width = width - bar_right, .height = height};
    Rect const top = {.x = 0, .y = 0, .width = width, .height = bar_top};
    Rect const bottom = {.x = 0, .y = bar_bottom, .width = width, .height = height - bar_bottom};
    Rect const top_left = {.x = 0, .y = 0, .width = bar_left, .height = bar_top};
    Rect const top_right = {.x = bar_right, .y = 0, .width = width - bar_right, .height = bar_top};
    Rect const bottom_left = {.x = 0, .y = bar_bottom, .width = bar_left, .height = height - bar_bottom};
    Rect const bottom_right = {.x = bar_right, .y = bar_bottom, .width = width - bar_right, .height = height - bar_bottom};
    std::array<Rect const*, 4> panes = {};
    switch (mode) {
    case SplitterMode::left_right:
        *area = index == 0 ? left : right;
        return;
    case SplitterMode::top_bottom:
        panes = {&top, &bottom, nullptr, nullptr};
        break;
    case SplitterMode::top_two_bottom:
        panes = {&top, &bottom_left, &bottom_right, nullptr};
        break;
    case SplitterMode::left_two_right:
        panes = {&left, &top_right, &bottom_right, nullptr};
        break;
    case SplitterMode::two_top_bottom:
        panes = {&top_left, &top_right, &bottom, nullptr};
        break;
    case SplitterMode::two_left_right:
        panes = {&top_left, &right, &bottom_left, nullptr};
        break;
    default:
        panes = {&top_left, &top_right, &bottom_left, &bottom_right};
        break;
    }
    if (static_cast<std::uint32_t>(index) >= panes.size() || panes[static_cast<std::size_t>(index)] == nullptr) {
        return;
    }
    *area = *panes[static_cast<std::size_t>(index)];
}

void SplitterView::layout() {
    auto const children = static_cast<std::int32_t>(child_views.size());
    if (children >= 1) {
        auto const count = std::min(children, MAXIMUM_PANES);
        for (std::int32_t index = 0; index != count; ++index) {
            auto const child = child_view_at(index);
            Rect area = {};
            if (static_cast<std::uint32_t>(pane_count()) > static_cast<std::uint32_t>(index)) {
                pane_rect(index, &area);
                child->set_rect(&area);
                child->set_visible(true);
            } else {
                child->set_visible(false);
            }
        }
    }
    auto& vertical = (*vertical_bar);
    auto& horizontal = (*horizontal_bar);
    auto& knob = *center_knob;
    if (mode == SplitterMode::single || mode > SplitterMode::quad) {
        horizontal.visible = false;
        vertical.visible = false;
        knob.visible = false;
        return;
    }
    auto const width = rect.width;
    auto const height = rect.height;
    auto const bar_left = split_position.x - splitter_size.width / 2;
    auto const bar_top = split_position.y - splitter_size.height / 2;
    Rect const full_vertical = {.x = bar_left, .y = 0, .width = splitter_size.width, .height = height};
    Rect const full_horizontal = {.x = 0, .y = bar_top, .width = width, .height = splitter_size.height};
    switch (mode) {
    case SplitterMode::left_right:
        vertical.visible = true;
        vertical.rect = full_vertical;
        horizontal.visible = false;
        knob.visible = false;
        return;
    case SplitterMode::top_bottom:
        horizontal.visible = true;
        horizontal.rect = full_horizontal;
        vertical.visible = false;
        knob.visible = false;
        return;
    case SplitterMode::top_two_bottom:
        horizontal.visible = true;
        horizontal.rect = full_horizontal;
        vertical.visible = true;
        vertical.rect = {.x = bar_left, .y = bar_top + splitter_size.height, .width = splitter_size.width,
                         .height = height - (bar_top + splitter_size.height)};
        break;
    case SplitterMode::left_two_right:
        horizontal.visible = true;
        horizontal.rect = {.x = bar_left + splitter_size.width, .y = bar_top, .width = width - (bar_left + splitter_size.width),
                           .height = splitter_size.height};
        vertical.visible = true;
        vertical.rect = full_vertical;
        break;
    case SplitterMode::two_top_bottom:
        horizontal.visible = true;
        horizontal.rect = full_horizontal;
        vertical.visible = true;
        vertical.rect = {.x = bar_left, .y = 0, .width = splitter_size.width, .height = bar_top};
        break;
    case SplitterMode::two_left_right:
        horizontal.visible = true;
        horizontal.rect = {.x = 0, .y = bar_top, .width = bar_left, .height = splitter_size.height};
        vertical.visible = true;
        vertical.rect = full_vertical;
        break;
    default:
        horizontal.visible = true;
        horizontal.rect = full_horizontal;
        vertical.visible = true;
        vertical.rect = full_vertical;
        break;
    }
    knob.visible = true;
    center_knob->position = static_cast<SplitterKnobPosition>(mode);
    knob.rect = {.x = bar_left, .y = bar_top, .width = splitter_size.width, .height = splitter_size.height};
}

void SplitterView::set_split_fractions(float horizontal, float vertical) {
    split_fraction_x = horizontal > 0.0f ? std::fmin(horizontal, 1.0f) : 0.0f;
    split_fraction_y = vertical > 0.0f ? std::fmin(vertical, 1.0f) : 0.0f;
    auto const width = rect.width;
    auto const new_x = clamped_split_position(static_cast<std::int32_t>(split_fraction_x * static_cast<float>(width)), width);
    auto const old_x = split_position.x;
    auto horizontal_invalidated = false;
    if (new_x != old_x) {
        auto const height = rect.height;
        Rect const area = {
            .x = std::min(old_x, new_x) - splitter_size.width / 2 - 1,
            .y = 0,
            .width = std::abs(new_x - old_x) + splitter_size.width + 2,
            .height = height,
        };
        split_position.x = new_x;
        if (height >= 1 && area.width > 0) {
            invalidate_area(&area);
            horizontal_invalidated = true;
        }
    }
    auto const height = rect.height;
    auto const new_y = clamped_split_position(static_cast<std::int32_t>(split_fraction_y * static_cast<float>(height)), height);
    auto const old_y = split_position.y;
    if (new_y == old_y) {
        return;
    }
    Rect const area = {
        .x = 0,
        .y = std::min(old_y, new_y) - splitter_size.height / 2 - 1,
        .width = rect.width,
        .height = splitter_size.height + std::abs(new_y - old_y) + 2,
    };
    split_position.y = new_y;
    if (area.height < 1 || area.width <= 0) {
        return;
    }
    invalidate_area(&area);
    if (horizontal_invalidated) {
        layout();
    }
}

void SplitterView::set_mode(SplitterMode new_mode) {
    if (mode == new_mode) {
        return;
    }
    mode = new_mode;
    layout();
    invalidate_area(nullptr);
}

void SplitterView::set_pane_size(std::int32_t index, Size const* size) {
    if (mode == SplitterMode::single) {
        return;
    }
    if (mode != SplitterMode::left_right) {
        log_leveled(LogLevel::warning, "%s\n", "setSplitPosForView not implemented yet for specific splitter mode");
        return;
    }
    if (index == 1) {
        log_leveled(LogLevel::warning, "%s\n", "setSplitPosForView not implemented yet for specific view");
        return;
    }
    if (index != 0) {
        return;
    }
    auto const bar_width = splitter_size.width;
    auto const half_bar = bar_width / 2;
    auto position = size->width + half_bar;
    if (position < MINIMUM_SPLIT_POSITION) {
        position = MINIMUM_SPLIT_POSITION;
    } else {
        position = std::min(rect.width - SPLIT_END_MARGIN, position);
    }
    auto const previous = split_position.x;
    if (position == previous) {
        return;
    }
    auto const height = rect.height;
    Rect area = {.x = 0, .y = 0, .width = 0, .height = height};
    std::int32_t distance = 0;
    if (previous < position) {
        area.x = ~half_bar + previous;
        distance = position - previous;
    } else {
        area.x = ~half_bar + position;
        distance = previous - position;
    }
    auto const covered = distance + bar_width;
    area.width = covered + 2;
    split_position.x = position;
    if (height < 1) {
        return;
    }
    if (covered <= -2) {
        return;
    }
    invalidate_area(&area);
    if (rect.width >= 1) {
        split_fraction_x = static_cast<float>(split_position.x) / static_cast<float>(rect.width);
    }
    if (rect.height >= 1) {
        split_fraction_y = static_cast<float>(split_position.y) / static_cast<float>(rect.height);
    }
    layout();
}

SplitterView::~SplitterView() = default;

bool SplitterView::mouse_cursor(Point const*, IntrusivePointer<SystemCursor>* cursor) {
    auto type = SystemCursorType::image;
    if (hover_axes == (SplitterAxis::horizontal | SplitterAxis::vertical)) {
        type = SystemCursorType::resize_all;
    } else if (hover_axes == SplitterAxis::vertical) {
        type = SystemCursorType::vertical_resize;
    } else if (hover_axes == SplitterAxis::horizontal) {
        type = SystemCursorType::horizontal_resize;
    } else {
        return false;
    }
    cursor->reset(SystemCursor::for_type(type).release_ownership());
    return true;
}

bool SplitterView::add_child_view(IntrusivePointer<View> const* child) {
    auto added = false;
    {
        auto const copy = IntrusivePointer<View>::retained(child->get());
        added = View::add_child_view(&copy);
    }
    if (!added) {
        return false;
    }
    auto* const added_view = child->get();
    auto const index = static_cast<std::int32_t>(child_views.size()) - 1;
    if (index < 0 || static_cast<std::uint32_t>(pane_count()) <= static_cast<std::uint32_t>(index)) {
        added_view->set_visible(false);
        return true;
    }
    Rect pane;
    pane_rect(index, &pane);
    added_view->set_rect(&pane);
    added_view->set_visible(true);
    return true;
}

SplitterAxis SplitterView::hit_test(Point const* point) const {
    auto const left = split_position.x - splitter_size.width / 2;
    auto const right = left + splitter_size.width;
    auto const top = split_position.y - splitter_size.height / 2;
    auto const bottom = top + splitter_size.height;
    auto const inside_x = point->x >= left && point->x <= right;
    auto const inside_y = point->y >= top && point->y <= bottom;
    auto const inside = inside_x && inside_y;
    auto const none = SplitterAxis{};
    auto const both = SplitterAxis::horizontal | SplitterAxis::vertical;
    switch (mode) {
    case SplitterMode::left_right:
        return inside_x ? SplitterAxis::horizontal : none;
    case SplitterMode::top_bottom:
        return inside_y ? SplitterAxis::vertical : none;
    case SplitterMode::top_two_bottom:
        if (inside) {
            return both;
        }
        if (!inside_x || point->y < bottom) {
            return inside_y ? SplitterAxis::vertical : none;
        }
        return SplitterAxis::horizontal;
    case SplitterMode::left_two_right:
        if (inside) {
            return both;
        }
        if (inside_x || !inside_y) {
            return inside_x ? SplitterAxis::horizontal : none;
        }
        return point->x >= right ? SplitterAxis::vertical : none;
    case SplitterMode::two_top_bottom:
        if (inside) {
            return both;
        }
        if (!inside_x || point->y > top) {
            return inside_y ? SplitterAxis::vertical : none;
        }
        return SplitterAxis::horizontal;
    case SplitterMode::two_left_right:
        if (inside) {
            return both;
        }
        if (inside_x || !inside_y) {
            return inside_x ? SplitterAxis::horizontal : none;
        }
        return point->x <= left ? SplitterAxis::vertical : none;
    case SplitterMode::quad:
        if (inside || inside_x) {
            return inside ? both : SplitterAxis::horizontal;
        }
        return inside_y ? SplitterAxis::vertical : none;
    default:
        return none;
    }
}

bool SplitterView::mouse_button(MouseButton button, bool state, Point const* point, KeyModifier const*) {
    if (button == MouseButton::left && state) {
        drag_axes = hit_test(point);
        last_pointer = *point;
        drag_y = split_position.y;
        drag_x = split_position.x;
        return true;
    }
    drag_axes = {};
    return true;
}

bool SplitterView::mouse_moved(Point const* point) {
    View::mouse_moved(point);
    auto const axes = drag_axes;
    if (axes == SplitterAxis{}) {
        hover_axes = hit_test(point);
        return true;
    }
    auto const pointer_x = point->x;
    auto const pointer_y = point->y;
    hover_axes = axes;
    auto changed = false;
    if (has_flag(axes, SplitterAxis::horizontal)) {
        auto const dragged = drag_x + (pointer_x - last_pointer.x);
        drag_x = dragged;
        last_pointer.x = pointer_x;
        auto const target = clamped_split_position(dragged, rect.width);
        auto const current = split_position.x;
        if (target != current) {
            auto const height = rect.height;
            auto const bar_width = splitter_size.width;
            Rect area = {.x = ~(bar_width / 2) + std::min(current, target), .y = 0, .width = 0, .height = height};
            auto const covered = std::abs(target - current) + bar_width;
            area.width = covered + 2;
            split_position.x = target;
            if (height >= 1 && covered > -2) {
                invalidate_area(&area);
                if (rect.width >= 1) {
                    split_fraction_x = static_cast<float>(split_position.x) / static_cast<float>(rect.width);
                }
                changed = true;
            }
        }
    }
    if (has_flag(axes, SplitterAxis::vertical)) {
        auto const dragged = drag_y + (pointer_y - last_pointer.y);
        drag_y = dragged;
        last_pointer.y = pointer_y;
        auto const target = clamped_split_position(dragged, rect.height);
        auto const current = split_position.y;
        if (target != current) {
            auto const width = rect.width;
            auto const bar_height = splitter_size.height;
            Rect const area = {.x = 0, .y = ~(bar_height / 2) + std::min(current, target), .width = width, .height = bar_height + std::abs(target - current) + 2};
            split_position.y = target;
            if (area.height >= 1 && width > 0) {
                invalidate_area(&area);
                if (rect.height >= 1) {
                    split_fraction_y = static_cast<float>(split_position.y) / static_cast<float>(rect.height);
                }
                layout();
                return true;
            }
        }
    }
    if (changed) {
        layout();
    }
    return true;
}

template <typename Element>
void install_view_element(View& owner, IntrusivePointer<Element>& slot) {
    auto* element = new Element();
    element->apply_current_skin();
    slot.reset(element);
    owner.add_element(slot.get());
}

SplitterView::SplitterView() {
    install_view_element(*this, vertical_bar);
    install_view_element(*this, horizontal_bar);
    install_view_element(*this, center_knob);
    split_position = {.x = static_cast<std::int32_t>(static_cast<float>(rect.width) * 0.5f),
                      .y = static_cast<std::int32_t>(static_cast<float>(rect.height) * 0.5f)};
    apply_current_skin();
}

char const* SplitterView::skin_class_name() const {
    return "splitterView";
}

SplitterView* SplitterView::as_splitter_view() {
    return this;
}
}
