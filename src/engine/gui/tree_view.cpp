#include "engine/gui/tree_view.hpp"

#include "engine/gui/font.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_tree_item.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/selection_gui_rect_element_object.hpp"
#include "engine/gui/tree_item.hpp"
#include "engine/gui/tree_item_iterator.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace engine::gui {
char const* TreeView::TreeViewOpenButton::skin_class_name() const {
    return "treeOpenButton";
}

char const* TreeView::TreeViewCloseButton::skin_class_name() const {
    return "treeCloseButton";
}

char const* TreeView::TreeViewLastOpenButton::skin_class_name() const {
    return "treeLastOpenButton";
}

char const* TreeView::TreeViewLastCloseButton::skin_class_name() const {
    return "treeLastCloseButton";
}

char const* TreeView::TreeViewLine::skin_class_name() const {
    return "treeLine";
}

char const* TreeView::TreeViewItemLine::skin_class_name() const {
    return "treeItemLine";
}

char const* TreeView::TreeViewLastItemLine::skin_class_name() const {
    return "treeLastItemLine";
}

bool TreeView::accepts_focus() {
    return true;
}

namespace {
constexpr std::int32_t DEFAULT_TEXT_MARGIN = 2;

template <typename Element>
void install_element(IntrusivePointer<GUIRectElementObject>& slot) {
    IntrusivePointer<Element> element(new Element());
    element->apply_current_skin();
    slot = IntrusivePointer<GUIRectElementObject>(std::move(element));
}
}

bool TreeView::keeps_root_open() const {
    return root_always_open;
}

TreeView::TreeView(SelectMode mode, bool root_always_open_option)
    : root_always_open(root_always_open_option), select_mode(mode) {
    install_element<TreeViewOpenButton>(open_button);
    install_element<TreeViewCloseButton>(close_button);
    install_element<TreeViewItemLine>(item_line);
    install_element<TreeViewLine>(line);
    install_element<TreeViewLastItemLine>(last_item_line);
    install_element<TreeViewLastOpenButton>(last_open_button);
    install_element<TreeViewLastCloseButton>(last_close_button);
    selection.reset(new SelectionGUIRectElementObject());
    text_margin_left = DEFAULT_TEXT_MARGIN;
    text_margin_right = DEFAULT_TEXT_MARGIN;
    flags |= static_cast<std::uint32_t>(ViewFlag::focusable);
    apply_current_skin();
}

TreeView::~TreeView() = default;

void TreeView::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(skin, skin_class, style);
    auto new_font = style->find_font("font");
    font = std::move(new_font);
    style->find_insets("contentInsets", &content_insets, true);
    style->find_size("buttonSize", &button_size, true);
    for (auto* element : {open_button.get(), close_button.get(), item_line.get(), line.get(), last_item_line.get(), last_open_button.get(), last_close_button.get()}) {
        element->rect.x = 0;
        element->rect.y = 0;
        element->rect.width = button_size.width;
        element->rect.height = button_size.height;
    }
    item_size = button_size;
    if (font == nullptr) {
        return;
    }
    if (font->height() > static_cast<float>(item_size.height)) {
        item_size.height = static_cast<std::int32_t>(font->height());
    }
}

void TreeView::refresh_content_size() {
    Size content = {.width = content_insets.left, .height = content_insets.top};
    if (root != nullptr) {
        if (keeps_root_open()) {
            root->open = true;
        }
        content = layout_item(content_insets.left, content_insets.top, root.get());
    }
    set_preferred_size(content_insets.right + content.width, content_insets.bottom + content.height);
}

void TreeView::set_root_always_open(bool enabled) {
    root_always_open = enabled;
    refresh_content_size();
    invalidate_area(nullptr);
    invalidate_area(nullptr);
}

void TreeView::refresh_layout() {
    refresh_content_size();
    invalidate_area(nullptr);
}

void TreeView::set_select_mode(SelectMode mode) {
    if (select_mode == mode) {
        return;
    }
    select_mode = mode;
    refresh_content_size();
    invalidate_area(nullptr);
    invalidate_area(nullptr);
}

void TreeView::fire_item_double_clicked(std::int32_t index) {
    fire_simple_event(ViewEvent::tree_item_double_clicked, index);
}

void TreeView::fire_item_toggled(std::int32_t index) {
    fire_simple_event(ViewEvent::tree_item_toggled, index);
}

void TreeView::fire_selection_changed(std::int32_t index, bool control, bool shift) {
    Variant const first = control;
    Variant const second = shift;
    fire_event(ViewEvent::tree_selection_changed, index, first, second);
}

void TreeView::set_root(TreeItem* new_root) {
    auto* const previous = root.get();
    if (previous == new_root) {
        return;
    }
    root = IntrusivePointer<TreeItem>::retained(new_root);
    refresh_content_size();
    invalidate_area(nullptr);
    invalidate_area(nullptr);
}

IntrusivePointer<TreeItem> TreeView::root_item() const {
    return IntrusivePointer<TreeItem>::retained(root.get());
}

Size TreeView::layout_item(std::int32_t x, std::int32_t y, TreeItem* item) {
    if (font == nullptr) {
        return {};
    }
    auto indent_x = x;
    if (root.get() != item || !keeps_root_open()) {
        indent_x += item_size.width;
    }
    auto const margins = static_cast<float>(text_margin_left + text_margin_right);
    auto const text_extent = static_cast<std::int32_t>(font->text_width(item->text.wide.data(), item->text.wide.size()) + margins);
    auto right_edge = indent_x + text_extent;
    auto total_height = item_size.height;
    item->has_rect = true;
    item->rect = {.x = indent_x, .y = y, .width = text_extent, .height = total_height};
    auto const child_count = static_cast<std::int32_t>(item->children.size());
    if (item->open) {
        auto child_y = item_size.height + y;
        for (std::int32_t index = 0; index < child_count; ++index) {
            auto child = item->child_at(index);
            auto const extent = layout_item(indent_x, child_y, child.get());
            right_edge = right_edge > extent.width ? right_edge : extent.width;
            total_height += extent.height;
            child_y += extent.height;
        }
    } else {
        for (std::int32_t index = 0; index < child_count; ++index) {
            auto child = item->child_at(index);
            reset_item_rects(child.get());
        }
    }
    return {.width = right_edge, .height = total_height};
}

void TreeView::reset_item_rects(TreeItem* item) {
    item->has_rect = false;
    item->rect = {};
    auto const child_count = static_cast<std::int32_t>(item->children.size());
    for (std::int32_t index = 0; index < child_count; ++index) {
        auto child = item->child_at(index);
        reset_item_rects(child.get());
    }
}

TreeItem* TreeView::item_at_counter(std::int32_t* counter, std::int32_t index, TreeItem* item) {
    if (*counter == index) {
        return item;
    }
    *counter += 1;
    for (auto const& child : item->children) {
        if (auto* found = item_at_counter(counter, index, child.get()); found != nullptr) {
            return found;
        }
    }
    return nullptr;
}

bool TreeView::index_of_item(std::int32_t* counter, TreeItem* item, TreeItem* target) {
    if (target == item) {
        return true;
    }
    *counter += 1;
    auto const child_count = static_cast<std::int32_t>(item->children.size());
    for (std::int32_t index = 0; index < child_count; ++index) {
        if (index_of_item(counter, item->children[index].get(), target)) {
            return true;
        }
    }
    return false;
}

bool TreeView::find_selected_after(std::int32_t after_index, TreeItem* item, std::int32_t* counter) {
    if (item->selected && *counter > after_index) {
        return true;
    }
    *counter += 1;
    auto const child_count = static_cast<std::int32_t>(item->children.size());
    for (std::int32_t index = 0; index < child_count; ++index) {
        auto child = item->child_at(index);
        if (find_selected_after(after_index, child.get(), counter)) {
            return true;
        }
    }
    return false;
}

std::int32_t TreeView::item_index(TreeItem* item) {
    if (root == nullptr) {
        return -1;
    }
    std::int32_t counter = 0;
    if (!index_of_item(&counter, root.get(), item)) {
        return -1;
    }
    return counter;
}

std::int32_t TreeView::selected_index() {
    if (root == nullptr) {
        return -1;
    }
    std::int32_t counter = 0;
    if (!find_selected_after(-1, root.get(), &counter)) {
        return -1;
    }
    return counter;
}

std::int32_t TreeView::next_selected_index(std::int32_t index) {
    if (root == nullptr) {
        return -1;
    }
    std::int32_t counter = 0;
    if (!find_selected_after(index, root.get(), &counter)) {
        return -1;
    }
    return counter;
}

std::int32_t TreeView::previous_selected_index(std::int32_t limit) {
    if (root == nullptr) {
        return -1;
    }
    std::int32_t counter = 0;
    std::int32_t result = -1;
    auto found = find_selected_after(-1, root.get(), &counter);
    auto current = counter;
    while (found && current < limit) {
        counter = 0;
        found = find_selected_after(current, root.get(), &counter);
        result = current;
        current = counter;
    }
    return result;
}

IntrusivePointer<TreeItem> TreeView::item_at_index(std::int32_t index) {
    IntrusivePointer<TreeItem> result;
    if (index < 0 || root == nullptr) {
        return result;
    }
    std::int32_t counter = 0;
    auto* const item = item_at_counter(&counter, index, root.get());
    if (item == nullptr) {
        return result;
    }
    result = IntrusivePointer<TreeItem>::retained(item);
    return result;
}

void TreeView::scroll_item_visible(std::int32_t index) {
    if (index < 0 || root == nullptr) {
        return;
    }
    std::int32_t counter = 0;
    auto* const found = item_at_counter(&counter, index, root.get());
    if (found == nullptr) {
        return;
    }
    auto const item = IntrusivePointer<TreeItem>::retained(found);
    if (item->has_rect) {
        scroll_rect_visible(&item->rect);
    }
}

std::int32_t TreeView::previous_visible_index(std::int32_t index, IntrusivePointer<TreeItem>* item_slot) {
    auto candidate = index;
    while (true) {
        candidate -= 1;
        if (candidate < 0 || root == nullptr) {
            break;
        }
        std::int32_t counter = 0;
        auto* const item = item_at_counter(&counter, candidate, root.get());
        if (item == nullptr) {
            break;
        }
        auto held = IntrusivePointer<TreeItem>::retained(item);
        if (!item->has_rect) {
            continue;
        }
        if (item != item_slot->get()) {
            *item_slot = IntrusivePointer<TreeItem>::retained(item);
        }
        return candidate;
    }
    item_slot->reset();
    return -1;
}

std::int32_t TreeView::next_visible_index(std::int32_t index, IntrusivePointer<TreeItem>* item_slot) {
    auto candidate = index + 1;
    while (true) {
        if (index < -1 || root == nullptr) {
            break;
        }
        std::int32_t counter = 0;
        auto* const item = item_at_counter(&counter, candidate, root.get());
        if (item == nullptr) {
            break;
        }
        auto held = IntrusivePointer<TreeItem>::retained(item);
        if (item->has_rect) {
            if (item != item_slot->get()) {
                *item_slot = IntrusivePointer<TreeItem>::retained(item);
            }
            return candidate;
        }
        candidate += 1;
    }
    item_slot->reset();
    return -1;
}

std::int64_t TreeView::deselect_all() {
    if (root == nullptr) {
        return 0;
    }
    std::vector<IntrusivePointer<TreeItem>> deselected;
    TreeViewUtils::DeselectTreeIterator iterator(&deselected);
    root->iterate(&iterator);
    return static_cast<std::int64_t>(deselected.size());
}

bool TreeView::iterate(TreeItemIterator* iterator) {
    if (root == nullptr) {
        return true;
    }
    return root->iterate(iterator);
}

IntrusivePointer<TreeItem> TreeView::find_item(std::function<bool(RefObject*)> const& predicate) {
    TreeViewUtils::FindItemForUserObjectTreeIterator iterator;
    iterator.predicate = predicate;
    if (root != nullptr) {
        root->iterate(&iterator);
    }
    return iterator.found;
}

bool TreeView::iterate_with_index(std::function<bool(TreeItem*, std::int32_t)> const& visitor) {
    if (root == nullptr) {
        return true;
    }
    std::int32_t index = 0;
    return root->iterate_with_index(visitor, &index);
}

IntrusivePointer<TreeItem> TreeView::item_at_point(std::int32_t point_x, std::int32_t point_y, std::int32_t column_x, std::int32_t* row_y, bool* on_button,
                                               TreeItem* item) {
    IntrusivePointer<TreeItem> result;
    if (font == nullptr) {
        *on_button = false;
        return result;
    }
    if (!(keeps_root_open() && root.get() == item)) {
        if (point_x >= column_x) {
            auto const text_width = font->text_width(item->text.wide.data(), item->text.wide.size());
            auto const reach = static_cast<float>(item_size.width + column_x + text_margin_left + text_margin_right);
            auto const hit = !(text_width + reach < static_cast<float>(point_x)) && !(*row_y > point_y) && !(item_size.height + *row_y < point_y);
            if (hit) {
                *on_button = item_size.width + column_x > point_x;
                result = IntrusivePointer<TreeItem>::retained(item);
                return result;
            }
        }
    } else if (!(item_size.width + column_x > point_x)) {
        auto const text_width = font->text_width(item->text.wide.data(), item->text.wide.size());
        auto const reach = static_cast<float>(text_margin_left + (item_size.width + column_x) + text_margin_right);
        auto const hit = !(text_width + reach < static_cast<float>(point_x)) && !(*row_y > point_y) && !(item_size.height + *row_y < point_y);
        if (hit) {
            *on_button = false;
            if (item != result.get()) {
                result = IntrusivePointer<TreeItem>::retained(item);
            }
            return result;
        }
    }
    *row_y += item_size.height;
    if (!item->open) {
        *on_button = false;
        return result;
    }
    auto const child_count = static_cast<std::int32_t>(item->children.size());
    for (std::int32_t index = 0; index < child_count; ++index) {
        auto child = item->child_at(index);
        auto found = item_at_point(point_x, point_y, item_size.width + column_x, row_y, on_button, child.get());
        result = std::move(found);
        child.reset();
        if (result.get() != nullptr) {
            return result;
        }
    }
    *on_button = false;
    return result;
}

void TreeView::paint(Graphics* graphics) {
    draw_skin(graphics, nullptr);
    if (font == nullptr || root == nullptr) {
        return;
    }
    TreeViewAncestorLink const link{};
    auto column = content_insets.left;
    if (keeps_root_open()) {
        root->open = true;
        column -= item_size.width;
    }
    paint_item(graphics, column, content_insets.top, root.get(), true, true, &link);
}

std::int32_t TreeView::paint_item(Graphics* graphics, std::int32_t x, std::int32_t y, TreeItem* item, bool is_root, bool is_last,
                                  TreeViewAncestorLink const* ancestors) {
    if (font == nullptr) {
        return y;
    }
    auto const child_total = static_cast<std::int32_t>(item->children.size());
    auto const text_offset = static_cast<std::int32_t>((static_cast<float>(item_size.height) - font->height()) * 0.5f);
    auto const color = !item->inherits_color ? item->color : foreground_color;
    graphics->set_font(font.get());
    auto const& text = item->text.wide;
    auto const highlighted = item->selected && select_mode >= SelectMode::single && select_mode <= SelectMode::custom;
    if (highlighted) {
        auto* const selection_element = selection.get();
        selection_element->rect.x = item_size.width + x;
        selection_element->rect.y = y;
        auto const text_width = font->text_width(text.data(), text.size());
        selection_element->rect.width = static_cast<std::int32_t>(text_width + static_cast<float>(text_margin_right + text_margin_left));
        selection_element->rect.height = item_size.height;
        selection_element->paint(graphics);
        graphics->set_color(0xffffffff);
    } else {
        graphics->set_color(color);
    }
    graphics->draw_wide_text(item_size.width + x + text_margin_left, text_offset + y, LabelAlignment::start, LabelAlignment::start, text.data(),
                             text.size());
    if (!(is_root && keeps_root_open())) {
        GUIRectElementObject* element = nullptr;
        if (child_total >= 1) {
            auto* const opener = !is_last ? open_button.get() : last_open_button.get();
            auto* const closer = !is_last ? close_button.get() : last_close_button.get();
            element = !item->open ? opener : closer;
        } else {
            element = !is_last ? item_line.get() : last_item_line.get();
        }
        element->place_element(x, y, graphics);
    }
    y += item_size.height;
    if (!item->open) {
        return y;
    }
    auto const child_count = static_cast<std::int32_t>(item->children.size());
    auto const last_index = child_count - 1;
    if (last_index < 0) {
        return y;
    }
    for (std::int32_t index = 0; index < child_count; ++index) {
        auto child = item->child_at(index);
        auto column = x;
        auto const* link = ancestors;
        do {
            if (link->has_following_sibling) {
                line->place_element(column, y, graphics);
            }
            column -= item_size.width;
            link = link->next;
        } while (link != nullptr);
        TreeViewAncestorLink const node = {.next = ancestors, .has_following_sibling = index < last_index};
        y = paint_item(graphics, item_size.width + x, y, child.get(), false, index == last_index, &node);
    }
    return y;
}

bool TreeView::mouse_double_click(MouseButton button, Point const* point) {
    if (button != MouseButton::left) {
        return true;
    }
    bool on_button = false;
    if (root == nullptr) {
        return true;
    }
    auto point_x = point->x;
    auto const point_y = point->y;
    std::int32_t row_y = content_insets.top;
    if (keeps_root_open()) {
        point_x += item_size.width;
    }
    auto hit = item_at_point(point_x, point_y, content_insets.left, &row_y, &on_button, root.get());
    if (hit.get() != nullptr && !on_button) {
        fire_item_double_clicked(item_index(hit.get()));
    }
    return true;
}

bool TreeView::mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) {
    if (button != MouseButton::left || !down) {
        return true;
    }
    IntrusivePointer<TreeItem> anchor;
    auto const modifier_bits = *modifiers;
    bool on_button = false;
    auto point_x = point->x;
    auto const point_y = point->y;
    IntrusivePointer<TreeItem> hit;
    if (root != nullptr) {
        std::int32_t row_y = content_insets.top;
        if (keeps_root_open()) {
            point_x += item_size.width;
        }
        hit = item_at_point(point_x, point_y, content_insets.left, &row_y, &on_button, root.get());
        auto* const clicked = hit.get();
        if (clicked != nullptr && on_button) {
            if (static_cast<std::int32_t>(clicked->children.size()) >= 1) {
                clicked->open = !clicked->open;
                fire_item_toggled(item_index(clicked));
                refresh_content_size();
                invalidate_area(nullptr);
                invalidate_area(nullptr);
            }
        } else if (clicked != nullptr) {
            switch (select_mode) {
            case SelectMode::custom:
                anchor = hit;
                break;
            case SelectMode::multiple:
                if (clicked->selected) {
                    clicked->selected = false;
                    if (has_flag(modifier_bits, KeyModifier::command)) {
                        anchor = hit;
                        invalidate_area(nullptr);
                    } else {
                        if (deselect_all() != 0) {
                            invalidate_area(nullptr);
                        }
                        clicked->selected = true;
                    }
                } else if (has_flag(modifier_bits, KeyModifier::command)) {
                    clicked->selected = true;
                    anchor = hit;
                    invalidate_area(nullptr);
                } else if (!has_flag(modifier_bits, KeyModifier::shift)) {
                    deselect_all();
                    clicked->selected = true;
                    anchor = hit;
                    invalidate_area(nullptr);
                } else {
                    auto const clicked_index = item_index(clicked);
                    auto position = previous_selected_index(clicked_index);
                    if (position != -1) {
                        auto const last_position = std::max(clicked_index, position);
                        while (position != last_position) {
                            position += 1;
                            std::int32_t counter = 0;
                            auto* const range_item = item_at_counter(&counter, position, root.get());
                            IntrusivePointer<TreeItem> held;
                            if (range_item != nullptr) {
                                held = IntrusivePointer<TreeItem>::retained(range_item);
                            }
                            range_item->selected = true;
                        }
                        anchor = hit;
                        invalidate_area(nullptr);
                    } else {
                        position = next_selected_index(clicked_index);
                        if (position != -1) {
                            if (position > clicked_index) {
                                do {
                                    position -= 1;
                                    auto range_item = item_at_index(position);
                                    range_item->selected = true;
                                } while (position > clicked_index);
                            }
                            anchor = hit;
                            invalidate_area(nullptr);
                        }
                    }
                }
                break;
            case SelectMode::single:
                if (clicked->selected) {
                    if (has_flag(modifier_bits, KeyModifier::command)) {
                        clicked->selected = false;
                        anchor = hit;
                        invalidate_area(nullptr);
                    }
                } else {
                    deselect_all();
                    clicked->selected = true;
                    anchor = hit;
                    invalidate_area(nullptr);
                }
                break;
            default:
                break;
            }
        }
    }
    hit.reset();
    if (anchor.get() != nullptr && root != nullptr) {
        std::int32_t counter = 0;
        if (index_of_item(&counter, root.get(), anchor.get()) && counter != -1) {
            fire_selection_changed(counter, has_flag(modifier_bits, KeyModifier::command), has_flag(modifier_bits, KeyModifier::shift));
        }
    }
    return true;
}

bool TreeView::key_down(KeyCode key, std::int32_t, KeyAction action) {
    if (action == KeyAction::released || select_mode != SelectMode::single) {
        return false;
    }
    if (key != KeyCode::down && key != KeyCode::up) {
        return false;
    }
    if (root == nullptr) {
        return false;
    }
    IntrusivePointer<TreeItem> selected_slot;
    IntrusivePointer<TreeItem> candidate;
    std::int32_t target_index = -1;
    auto handled = false;
    std::int32_t counter = 0;
    auto const found = find_selected_after(-1, root.get(), &counter);
    auto const current_index = counter;
    auto const move_selection = [&] {
        std::int32_t lookup = 0;
        auto* const current_item = item_at_counter(&lookup, current_index, root.get());
        IntrusivePointer<TreeItem> held;
        if (current_item != nullptr) {
            held = IntrusivePointer<TreeItem>::retained(current_item);
        }
        if (!candidate->selected) {
            candidate->selected = true;
            selected_slot = candidate;
        }
        if (current_item->selected) {
            current_item->selected = false;
        }
    };
    if (key == KeyCode::up) {
        if (found && current_index > 0) {
            auto const previous_index = previous_visible_index(current_index, &candidate);
            if (previous_index != -1 && candidate.get() != nullptr) {
                target_index = previous_index;
                move_selection();
                handled = true;
            }
            candidate.reset();
        }
    } else if (found && current_index != -1) {
        auto const next_index = next_visible_index(current_index, &candidate);
        if (next_index != 0 && candidate.get() != nullptr) {
            target_index = next_index;
            move_selection();
            handled = true;
        }
        candidate.reset();
    }
    auto changed = false;
    if (selected_slot.get() != nullptr && root != nullptr) {
        std::int32_t position = 0;
        if (index_of_item(&position, root.get(), selected_slot.get()) && position != -1) {
            fire_selection_changed(position, false, false);
            changed = true;
        }
    }
    if (target_index != -1) {
        scroll_item_visible(target_index);
    }
    if (changed) {
        refresh_content_size();
        invalidate_area(nullptr);
        invalidate_area(nullptr);
    }
    return handled;
}

char const* TreeView::skin_class_name() const {
    return "treeView";
}

TreeView* TreeView::as_tree_view() {
    return this;
}
}
