#include "engine/gui/gui_string_edit_dialog.hpp"
#include "engine/flags.hpp"
#include "engine/scalar_math.hpp"

#include "engine/gui/button_view.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_button_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/label_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <new>
#include <string>
#include <utility>

namespace engine::gui {
namespace {

constexpr std::int32_t button_width_in_pixels = 0x50;
constexpr std::int32_t button_top_in_pixels = 0x3c;
constexpr auto window_style = WindowStyle::titled | WindowStyle::movable | WindowStyle::centered | WindowStyle::modal | WindowStyle::closable;

}

void StringEditDialog::add_to_content(View& child) {
    child.set_event_callback(object_event_callback);
    auto* const content = content_view_object();
    auto const reference = IntrusivePointer<View>::retained(&child);
    content->add_child_view(&reference);
}

StringEditDialog::StringEditDialog(StringEditFlag const* flags, char const* title, char const* text, char const* initial_value, std::int32_t maximum_length) {
    auto const button_width = scaled(button_width_in_pixels);
    auto const margin = scaled(10);
    auto const requested = *flags;
    trims_text = has_flag(requested, StringEditFlag::trims_text);
    requires_input = has_flag(requested, StringEditFlag::requires_input);
    requires_path = has_flag(requested, StringEditFlag::requires_path);
    requires_file_name = has_flag(requested, StringEditFlag::requires_file_name);
    std::string widest_text;
    for (auto remaining = maximum_length; remaining >= 1; --remaining) {
        widest_text.push_back('W');
    }
    value.assign(initial_value);
    auto style = window_style;
    set_style(&style);
    apply_current_skin();
    set_title_text(title);
    std::uint32_t const field_flags = 0;
    auto field = create_text_field_view(field_flags, TextFieldValueType::plain);
    field->set_string_value_checked(widest_text.c_str());
    auto const field_width = field->widest_line_width();
    if (has_flag(requested, StringEditFlag::integer_text)) {
        field->set_value_type(TextFieldValueType::integer);
        field->set_integer_value(std::atoi(value.c_str()));
    }
    auto label = create_label_view_with_text(text);
    auto const label_width = label->text_width();
    label->set_horizontal_alignment(LabelAlignment::end);
    set_rect((*label.get()),
             {.x = margin, .y = scaled(0x17), .width = label_width, .height = label->default_size.height});
    add_to_content((*label.get()));
    auto const margins = margin * 3;
    auto const text_and_field_width = label_width + field_width;
    auto content_width = text_and_field_width + margins;
    auto side_padding = 0;
    if (button_width * 2 > text_and_field_width) {
        auto const wide_width = margins + button_width * 2;
        side_padding = half_toward_zero(wide_width - content_width);
        content_width = wide_width;
    }
    Point const content_position = {.x = 0, .y = 0};
    set_content_rect(&content_position, content_width, scaled(0x64));
    auto ok_button = create_button_view_with_text("OK");
    set_rect((*ok_button.get()), {.x = half_toward_zero(content_width - margin) - button_width,
                                      .y = scaled(button_top_in_pixels),
                                      .width = button_width,
                                      .height = ok_button->default_size.height});
    ok_button->set_identifier("gui.ok");
    ok_button->set_default_button(true);
    add_to_content((*ok_button.get()));
    auto cancel_button = create_button_view_with_text("Cancel");
    set_rect((*cancel_button.get()), {.x = half_toward_zero(content_width + margin),
                                          .y = scaled(button_top_in_pixels),
                                          .width = button_width,
                                          .height = cancel_button->default_size.height});
    cancel_button->set_identifier("gui.cancel");
    add_to_content((*cancel_button.get()));
    set_rect((*field.get()), {.x = label_width + margin * 2 + side_padding,
                                  .y = scaled(0x14),
                                  .width = field_width,
                                  .height = field->default_size.height});
    field->set_string_value_checked(initial_value);
    field->set_identifier("stringeditfield");
    add_to_content((*field.get()));
    set_default_button_view(field.get());
}

void StringEditDialog::exchange_data(DataExchange* exchange) {
    exchange->string("stringeditfield", &value, trims_text);
    if (requires_input || trims_text) {
        exchange->validate_string_length_effect("stringeditfield", requires_input, trims_text);
    }
    if (requires_file_name) {
        exchange->validate_path_effect("stringeditfield", !requires_input, false, false);
        return;
    }
    if (requires_path) {
        exchange->validate_path_effect("stringeditfield", !requires_input, true, true);
    }
}

bool StringEditDialog::show_modal(StringEditFlag* buttons, char const* title, char const* text, std::string& value, std::int32_t maximum_length) {
    auto const requested_buttons = *buttons;
    IntrusivePointer<StringEditDialog> const dialog{new StringEditDialog(&requested_buttons, title, text, value.c_str(), maximum_length)};
    auto const accepted = dialog->run_modal() == DialogResult::accepted;
    if (accepted) {
        value = dialog->value;
    }
    return accepted;
}
}
