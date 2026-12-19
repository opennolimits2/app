#include "engine/gui/gui_message_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/button_view.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_button_view.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/image_bitmap.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/label_view.hpp"
#include "engine/wide_text.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace engine::gui {
namespace {

constexpr std::int32_t button_width_in_pixels = 0x50;
constexpr std::int32_t MARGIN_IN_PIXELS = 10;

struct CloseTarget {
    char const* identifier;
    DialogResult reason;
};

constexpr std::array CLOSE_TARGETS = {
    CloseTarget{"gui.cancel", DialogResult::cancelled},
    CloseTarget{"gui.no", DialogResult::answered_no},
    CloseTarget{"gui.ok", DialogResult::accepted},
    CloseTarget{"gui.okclose", DialogResult::accepted},
};

struct MessageLine {
    std::string text;
    std::string link;
};

IntrusivePointer<ButtonView> icon_button(IntrusivePointer<ButtonView> created, engine::FilePath const& icon) {
    created->set_button_view_icon(icon);
    return created;
}

IntrusivePointer<Bitmap> icon_for(MessageDialogFlag flags) {
    auto const* const current_skin = skin();
    if (current_skin == nullptr) {
        return {};
    }
    if (has_flag(flags, MessageDialogFlag::error_icon)) {
        return current_skin->bitmap("messageDialogIconError");
    }
    if (has_flag(flags, MessageDialogFlag::warning_icon)) {
        return current_skin->bitmap("messageDialogIconWarning");
    }
    if (has_flag(flags, MessageDialogFlag::info_icon)) {
        return current_skin->bitmap("messageDialogIconInfo");
    }
    if (has_flag(flags, MessageDialogFlag::question_icon)) {
        return current_skin->bitmap("messageDialogIconQuestion");
    }
    return {};
}

std::int32_t default_button_index(MessageDialogFlag flags, std::int32_t fallback) {
    auto const all_defaults = MessageDialogFlag::first_default | MessageDialogFlag::second_default | MessageDialogFlag::third_default;
    auto const defaults = flags & all_defaults;
    if (defaults == MessageDialogFlag::first_default) {
        return 1;
    }
    return fallback;
}

std::int32_t yes_no_cancel_default_index(MessageDialogFlag flags) {
    if ((flags & (MessageDialogFlag::second_default | MessageDialogFlag::third_default)) == MessageDialogFlag::second_default) {
        return 2;
    }
    return default_button_index(flags, 3);
}

bool split_link_markup(std::string const& markup, std::string& label, std::string& target) {
    auto const* position = markup.c_str();
    if (*position != '[') {
        return false;
    }
    ++position;
    while (*position != ']') {
        if (*position == '\0') {
            return false;
        }
        label.push_back(*position++);
    }
    ++position;
    if (*position != '(') {
        return false;
    }
    ++position;
    while (*position != ')') {
        if (*position == '\0') {
            return false;
        }
        target.push_back(*position++);
    }
    return true;
}
}

void MessageDialog::remove_from_content(View& child) {
    auto* const content = content_view_object();
    content->remove_child_view(&child);
}

void MessageDialog::add_button(IntrusivePointer<ButtonView>& slot, IntrusivePointer<ButtonView> created, char const* identifier, bool is_default) {
    slot = std::move(created);
    auto& view = (*slot.get());
    view.set_identifier(identifier);
    view.set_default_button(is_default);
    view.flags = (view.flags & ~static_cast<std::uint32_t>(ViewFlag::focusable)) | (is_default ? static_cast<std::uint32_t>(ViewFlag::focusable) : 0u);
    view.set_event_callback(object_event_callback);
    add_to_content(view);
}

MessageDialog::MessageDialog(char const* title, char const* text, MessageDialogFlag requested_buttons) {
    buttons = requested_buttons;
    icon_size = scaled(0x20);
    auto const margin = scaled(MARGIN_IN_PIXELS);
    auto window_style = WindowStyle::titled | WindowStyle::movable | WindowStyle::centered | WindowStyle::modal | WindowStyle::closable;
    set_style(&window_style);
    apply_current_skin();
    set_title_text(title);
    auto const icon = icon_for(buttons);
    auto const flags = buttons;
    if (has_flag(flags, MessageDialogFlag::yes_no_cancel)) {
        auto const selected = yes_no_cancel_default_index(flags);
        if (!has_flag(flags, MessageDialogFlag::icon_buttons)) {
            add_button(first_button, create_button_view_with_text("Yes"), "gui.yes", selected == 1);
            add_button(second_button, create_button_view_with_text("No"), "gui.no", selected == 2);
        } else {
            add_button(first_button, icon_button(create_button_view(), engine::FilePath("base:data/graphics/icons/thumbup.png")),
                       "gui.yes", selected == 1);
            add_button(second_button, icon_button(create_button_view(), engine::FilePath("base:data/graphics/icons/thumbdown.png")),
                       "gui.no", selected == 2);
        }
        add_button(third_button, create_button_view_with_text("Cancel"), "gui.cancel", selected == 3);
    } else if (has_flag(flags, MessageDialogFlag::yes_no)) {
        auto const selected = default_button_index(flags, 2);
        if (!has_flag(flags, MessageDialogFlag::icon_buttons)) {
            add_button(first_button, create_button_view_with_text("Yes"), "gui.yes", selected == 1);
            add_button(second_button, create_button_view_with_text("No"), "gui.no", selected == 2);
        } else {
            add_button(first_button, icon_button(create_button_view(), engine::FilePath("base:data/graphics/icons/thumbup.png")),
                       "gui.yes", selected == 1);
            add_button(second_button, icon_button(create_button_view_with_text(""), engine::FilePath("base:data/graphics/icons/thumbdown.png")),
                       "gui.no", selected == 2);
        }
    } else if (has_flag(flags, MessageDialogFlag::ok_cancel)) {
        auto const selected = default_button_index(flags, 3);
        add_button(first_button, create_button_view_with_text("OK"), "gui.ok", selected == 1);
        add_button(second_button, create_button_view_with_text("Cancel"), "gui.cancel", selected == 3);
    } else {
        add_button(first_button, create_button_view_with_text("OK"), "gui.ok", true);
    }
    if (icon.get() != nullptr) {
        std::uint32_t const image_flags = 0;
        icon_view = create_image_view(image_flags);
        set_rect((*icon_view.get()), {.x = margin, .y = margin, .width = icon_size, .height = icon_size});
        icon_view->set_event_callback(object_event_callback);
        add_to_content(*icon_view.get());
        auto const image = create_image_bitmap(icon.get());
        icon_view->set_image(image.get());
    }
    layout_text(text);
}

void MessageDialog::layout_text(char const* text) {
    auto const flags = buttons;
    auto available_width = screen_size()->width;
    auto const margin = scaled(MARGIN_IN_PIXELS);
    auto const line_break_margin = scaled(30);
    auto const space_break_margin = scaled(100);
    for (auto const& label : text_labels) {
        remove_from_content((*label.get()));
    }
    text_labels.clear();
    available_width -= margin * 2;
    if (icon_view.get() != nullptr) {
        available_width -= margin + icon_size;
    }
    auto const font = skin_font(skin(), "standard", false, 0);
    if (font.get() == nullptr) {
        return;
    }
    std::vector<MessageLine> lines;
    lines.reserve(10);
    std::string current;
    std::wstring wide;
    auto const line_limit = available_width - line_break_margin;
    auto const space_limit = available_width - space_break_margin;
    auto const* position = text;
    for (;;) {
        auto const* const character_position = position;
        auto const character = *position++;
        if (character == '\n') {
            lines.push_back({.text = current});
            current.clear();
            continue;
        }
        if (character == '\r') {
            continue;
        }
        if (character == '\0') {
            break;
        }
        if (has_flag(flags, MessageDialogFlag::markup_links) && character == '[') {
            if (!current.empty()) {
                lines.push_back({.text = current});
                current.clear();
            }
            current.push_back('[');
            position = character_position + 1;
            for (;;) {
                auto const link_character = *position++;
                if (link_character == '\0') {
                    --position;
                    break;
                }
                current.push_back(link_character);
                if (link_character == ')') {
                    break;
                }
            }
            lines.push_back({.text = current});
            current.clear();
            continue;
        }
        current.push_back(character);
        assign_wide_from_utf8(wide, current.c_str());
        auto const width = static_cast<std::int32_t>(std::ceil(font->text_width(wide.data(), wide.size())));
        if (line_limit > width && (character != ' ' || space_limit >= width)) {
            continue;
        }
        lines.push_back({.text = current});
        current.clear();
    }
    if (!current.empty()) {
        lines.push_back({.text = current});
    }
    if (has_flag(flags, MessageDialogFlag::markup_links)) {
        for (auto& line : lines) {
            std::string label;
            std::string target;
            if (split_link_markup(line.text, label, target)) {
                line.text = label;
                line.link = target;
            }
        }
    }
    auto maximum_width = std::int32_t{0};
    for (auto const& line : lines) {
        assign_wide_from_utf8(wide, line.text.c_str());
        auto const width = static_cast<std::int32_t>(font->text_width(wide.data(), wide.size()));
        maximum_width = std::max(maximum_width, width);
    }
    auto const* const icon = icon_view.get();
    auto text_x = margin;
    auto text_y = margin;
    if (icon != nullptr) {
        text_x = icon->rect.x + margin + icon->rect.width;
        if (lines.size() == 1) {
            auto const font_height = font->height();
            auto const centered = (static_cast<float>(icon->rect.height) - font_height) * 0.5f;
            text_y = static_cast<std::int32_t>(centered + static_cast<float>(icon->rect.y));
        }
    }
    for (auto const& line : lines) {
        auto label = create_label_view_with_string(line.text);
        if (!line.link.empty()) {
            label->set_link(line.link, &LabelView::open_link);
            std::uint32_t color = 0xff000000;
            find_skin_color(skin(), "urlTextColor", &color);
            label->set_foreground_color(color);
        }
        auto const line_height = static_cast<std::int32_t>(font->height());
        set_rect((*label.get()), {.x = text_x, .y = text_y, .width = maximum_width, .height = line_height});
        add_to_content(*label.get());
        label->set_event_callback(object_event_callback);
        text_labels.push_back(std::move(label));
        auto const font_height = font->height();
        text_y = static_cast<std::int32_t>(font_height + static_cast<float>(text_y));
    }
    if (icon != nullptr) {
        text_y = std::max(text_y, icon->rect.y + icon->rect.height);
    }
    layout_buttons(maximum_width + margin + text_x, text_y + margin);
}

void MessageDialog::layout_buttons(std::int32_t width, std::int32_t height) {
    auto const button_height = first_button.get() != nullptr ? first_button->default_size.height : scaled(0x14);
    auto const row_height = !has_flag(buttons, MessageDialogFlag::icon_buttons) ? button_height : button_height * 3;
    auto const margin = scaled(MARGIN_IN_PIXELS);
    auto total_width = margin * 2 + width;
    auto const button_width = scaled(button_width_in_pixels);
    auto const content_x = content_rect.x;
    auto const content_y = content_rect.y;
    auto const content_height = content_rect.height;
    auto place = [&](ButtonView& button, std::int32_t x) { set_rect(button, {.x = x, .y = height, .width = button_width, .height = row_height}); };
    auto buttons_bottom = row_height + height;
    if (auto* const first = first_button.get(); first != nullptr) {
        if (second_button.get() == nullptr) {
            if (button_width > width) {
                total_width = button_width + margin * 2;
            }
            place(*first, (total_width - button_width) / 2);
        } else if (third_button.get() == nullptr) {
            total_width = std::max(total_width, margin * 3 + button_width * 2);
            auto const middle = total_width / 2;
            auto const gap = margin / 2;
            place(*first, middle - (button_width + gap));
            place(*second_button.get(), middle + gap);
        } else {
            total_width = std::max(total_width, button_width * 3 + margin * 4);
            auto const middle = total_width / 2;
            auto const half_button = button_width / 2;
            place(*first, middle - (button_width + margin + half_button));
            place(*second_button.get(), middle - half_button);
            place(*third_button.get(), half_button + margin + middle);
        }
        buttons_bottom = first->rect.y + first->rect.height;
    }
    auto const total_height = buttons_bottom + margin;
    Point const position = {.x = content_x, .y = content_height + content_y - total_height};
    set_content_rect(&position, total_width, total_height);
}

bool MessageDialog::handle_object_event(GUIObject* source, ObjectEventData const* data) {
    if (data->type != static_cast<std::uint8_t>(ViewEvent::pressed)) {
        return false;
    }
    if (source->has_identifier("gui.ok")) {
        request_close(DialogResult::accepted);
        return true;
    }
    if (source->has_identifier("gui.cancel")) {
        request_close(DialogResult::cancelled);
        return true;
    }
    if (source->has_identifier("gui.yes")) {
        request_close(DialogResult::answered_yes);
        return true;
    }
    if (source->has_identifier("gui.no")) {
        request_close(DialogResult::answered_no);
        return true;
    }
    return false;
}

bool MessageDialog::handle_window_event(Window* source, WindowEvent type, std::int32_t, Variant const*, Variant const*) {
    if (type == WindowEvent::close_requested) {
        if (has_flag(buttons, MessageDialogFlag::close_cancels)) {
            request_close(DialogResult::cancelled);
            return true;
        }
        for (auto const& [identifier, reason] : CLOSE_TARGETS) {
            auto const view = source->find_view(identifier);
            if (view.get() != nullptr) {
                request_close(reason);
                return true;
            }
        }
        return false;
    }
    if (type != WindowEvent::hidden) {
        return false;
    }
    switch (result) {
    case DialogResult::accepted:
        accepted();
        break;
    case DialogResult::cancelled:
        cancelled();
        break;
    case DialogResult::answered_yes:
        answered_yes();
        break;
    case DialogResult::answered_no:
        answered_no();
        break;
    default:
        break;
    }
    return false;
}

void MessageDialog::accepted() {}

void MessageDialog::cancelled() {}

void MessageDialog::answered_yes() {}

void MessageDialog::answered_no() {}

void MessageDialog::add_to_content(View& child) {
    auto* const content = content_view_object();
    auto const reference = IntrusivePointer<View>::retained(&child);
    content->add_child_view(&reference);
}

DialogResult MessageDialog::show_modal(char const* title, char const* text, MessageDialogFlag const* buttons) {
    IntrusivePointer<MessageDialog> const dialog{new MessageDialog(title, text, *buttons)};
    return dialog->run_modal();
}
}
