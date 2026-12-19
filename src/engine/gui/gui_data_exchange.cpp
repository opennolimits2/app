#include "engine/gui/gui_data_exchange.hpp"

#include "engine/gui/base_id_object_searcher.hpp"
#include "engine/gui/default_view_finder.hpp"
#include "engine/gui/find_buddy_spin_button_view_iterator.hpp"
#include "engine/gui/find_next_focus_view_iterator.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_object_iterator_callback.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/image_bitmap.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/repaint_object_searcher.hpp"
#include "engine/gui/shortcut_key_iterator.hpp"
#include "engine/gui/tab_view.hpp"
#include "engine/gui/view_iterator_callback.hpp"
#include "engine/gui/view_searcher.hpp"
#include "engine/numeric_locale_scope.hpp"
#include "engine/settings_support.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace engine::gui {

bool DataExchange::exchanges_value(char const* name) const {
    return direction != DataExchangeDirection::validate && targets_view(name);
}

bool DataExchange::exchanges_view(char const* name) const {
    if (name == nullptr) {
        return false;
    }
    return view_name.empty() || std::string_view{view_name} == name;
}

std::int32_t DataExchange::exchange_integral(char const* name, std::int32_t value) {
    if (!exchanges_value(name)) {
        return value;
    }
    if (direction == DataExchangeDirection::from_controls) {
        window->get_view_integer(name, &value);
        return value;
    }
    window->set_view_integer(name, value);
    return value;
}

void DataExchange::check_box(char const* name, bool* value) {
    if (!exchanges_value(name)) {
        return;
    }
    if (direction == DataExchangeDirection::from_controls) {
        window->get_view_boolean(name, value);
        return;
    }
    window->set_view_boolean(name, *value);
}

void DataExchange::enabled(char const* name, bool* enabled) {
    if (!exchanges_value(name)) {
        return;
    }
    auto const view = window->find_view(name);
    if (view == nullptr) {
        return;
    }
    if (direction == DataExchangeDirection::from_controls) {
        *enabled = view->is_enabled();
    } else {
        view->set_enabled(*enabled);
    }
}

void DataExchange::integer(char const* name, std::int32_t* value) {
    if (!exchanges_value(name)) {
        return;
    }
    if (direction == DataExchangeDirection::from_controls) {
        window->get_view_integer(name, value);
        return;
    }
    window->set_view_integer(name, *value);
}

void DataExchange::short_value(char const* name, std::uint16_t* value) {
    auto const clamped = std::clamp(exchange_integral(name, *value), std::int32_t{0}, std::int32_t{0xffff});
    *value = static_cast<std::uint16_t>(clamped);
}

void DataExchange::byte(char const* name, std::uint8_t* value) {
    auto const clamped = std::clamp(exchange_integral(name, *value), std::int32_t{0}, std::int32_t{0xff});
    *value = static_cast<std::uint8_t>(clamped);
}

void DataExchange::boolean(char const* name, bool* value) {
    *value = exchange_integral(name, *value) > 0;
}

void DataExchange::color(char const* name, std::uint32_t* value) {
    if (!exchanges_value(name)) {
        return;
    }
    auto view = window->find_view(name);
    if (view.get() == nullptr) {
        return;
    }
    if (direction == DataExchangeDirection::from_controls) {
        *value = view->foreground_color;
        return;
    }
    view->set_foreground_color(*value);
}

void DataExchange::float_value(char const* name, float* value) {
    if (!exchanges_value(name)) {
        return;
    }
    auto number = static_cast<double>(*value);
    if (direction == DataExchangeDirection::from_controls) {
        window->get_view_numeric(name, &number);
        *value = static_cast<float>(number);
        return;
    }
    window->set_view_numeric(name, number);
}

void DataExchange::double_value(char const* name, double* value) {
    if (!exchanges_value(name)) {
        return;
    }
    if (direction == DataExchangeDirection::from_controls) {
        window->get_view_numeric(name, value);
        return;
    }
    window->set_view_numeric(name, *value);
}

void DataExchange::converted_float(char const* name, float* value, Converter* converter) {
    if (!exchanges_value(name)) {
        return;
    }
    if (direction == DataExchangeDirection::from_controls) {
        auto number = converter->convert(static_cast<double>(*value));
        window->get_view_numeric(name, &number);
        *value = static_cast<float>(converter->convert_back(number));
        return;
    }
    window->set_view_numeric(name, converter->convert(static_cast<double>(*value)));
}

void DataExchange::converted_double(char const* name, double* value, Converter* converter) {
    if (!exchanges_value(name)) {
        return;
    }
    if (direction == DataExchangeDirection::from_controls) {
        auto number = converter->convert(*value);
        window->get_view_numeric(name, &number);
        *value = converter->convert_back(number);
        return;
    }
    window->set_view_numeric(name, converter->convert(*value));
}

void DataExchange::set_label_text(char const* name, char const* text) {
    if (direction != DataExchangeDirection::to_controls) {
        return;
    }
    if (!targets_view(name)) {
        return;
    }
    window->set_view_text(name, text);
}

void DataExchange::path(char const* name, FilePath* value) {
    if (!exchanges_value(name)) {
        return;
    }
    std::string text;
    if (direction == DataExchangeDirection::from_controls) {
        window->get_view_string(name, &text);
        value->set_text(text.c_str());
        return;
    }
    value->get_text(text);
    window->set_view_string(name, text.c_str());
}

void DataExchange::path(char const* name, FilePath const& base, FilePath* value, PathFieldFlag flags) {
    if (direction == DataExchangeDirection::validate) {
        if (!has_flag(flags, PathFieldFlag::validated)) {
            return;
        }
        validate_path_effect(name, !has_flag(flags, PathFieldFlag::forbids_blank), !has_flag(flags, PathFieldFlag::forbids_protocol),
                             !has_flag(flags, PathFieldFlag::forbids_directories));
        return;
    }
    if (!targets_view(name)) {
        return;
    }
    if (has_flag(flags, PathFieldFlag::base_may_be_empty) && base.text.empty()) {
        path(name, value);
        return;
    }
    if (direction == DataExchangeDirection::from_controls) {
        window->get_view_path(name, base, value);
        return;
    }
    window->set_view_path(name, base, *value, true, false);
}

void DataExchange::path_list(char const* name, FilePath const& base, std::vector<FilePath>* paths) {
    if (!exchanges_value(name)) {
        return;
    }
    if (direction == DataExchangeDirection::from_controls) {
        window->get_view_path_list(name, base, paths);
        return;
    }
    window->set_view_path_list(name, base, *paths, true, false);
}

void DataExchange::path_list(char const* name, FilePath const& base, std::span<FilePath> paths) {
    if (!exchanges_value(name)) {
        return;
    }
    if (direction == DataExchangeDirection::to_controls) {
        window->set_view_path_list(name, base, paths, true, false);
        return;
    }
    std::vector<FilePath> parsed;
    window->get_view_path_list(name, base, &parsed);
    for (std::size_t index = 0; index < paths.size(); ++index) {
        if (index < parsed.size()) {
            paths[index].assign(parsed[index]);
        } else {
            paths[index].clear();
        }
    }
}

void DataExchange::string(char const* name, std::string* value, bool trim_text) {
    if (direction == DataExchangeDirection::validate) {
        return;
    }
    if (!exchanges_view(name)) {
        return;
    }
    auto const view = window->find_view(name);
    if (direction != DataExchangeDirection::from_controls) {
        if (view != nullptr) {
            view->set_string_value_checked(value->c_str());
        }
        return;
    }
    if (view != nullptr) {
        *value = view->string_value();
    }
    if (trim_text) {
        trim(*value);
    }
}

void DataExchange::image(char const* name, engine::Bitmap* bitmap) {
    if (bitmap == nullptr) {
        return;
    }
    if (direction != DataExchangeDirection::to_controls) {
        return;
    }
    if (!exchanges_view(name)) {
        return;
    }
    auto view = window->find_image_view(name);
    if (view.get() == nullptr) {
        return;
    }
    auto image = make_image_bitmap(bitmap, true);
    view->set_image(image.get());
}

namespace {
constexpr auto WARNING_BUTTONS = MessageDialogFlag::ok | MessageDialogFlag::warning_icon;

constexpr double RANGE_TOLERANCE = 7e-06;
}

void DataExchange::reject_input(View& view, char const* reason) {
    reveal_view(&view);
    auto const buttons = WARNING_BUTTONS;
    MessageDialog::show_modal("Input not valid", reason, &buttons);
    if (view.is_shown() && view.accepts_focus()) {
        view.set_focused(true);
    }
    valid = false;
}

void DataExchange::warn(char const* title, std::string const& text) {
    auto const buttons = WARNING_BUTTONS;
    MessageDialog::show_modal(title, text.c_str(), &buttons);
}

bool DataExchange::validates_view(char const* name) const {
    return direction == DataExchangeDirection::validate && valid && targets_view(name);
}

bool DataExchange::targets_view(char const* name) const {
    if (name == nullptr) {
        return false;
    }
    if (view_name.empty()) {
        return true;
    }
    if (std::strlen(name) != view_name.size()) {
        return false;
    }
    return std::memcmp(view_name.data(), name, view_name.size()) == 0;
}

void DataExchange::reveal_view(View* view) {
    if (view->is_shown()) {
        return;
    }
    auto current = IntrusivePointer<View>::retained(view);
    while (current != nullptr) {
        if (current->parent_view == nullptr) {
            return;
        }
        auto const parent = IntrusivePointer<View>::retained(current->parent_view);
        auto* const tab = parent->as_tab_view();
        if (tab != nullptr) {
            auto const selected = tab->valid_tab_selection();
            auto const index = tab->index_of_tab(current.get());
            if (index != selected) {
                if (index == -1) {
                    return;
                }
                tab->select_tab(index);
                auto const selected_after = tab->valid_tab_selection();
                auto const index_after = tab->index_of_tab(current.get());
                if (selected_after != index_after) {
                    return;
                }
                current = IntrusivePointer<View>::retained(view);
                continue;
            }
        }
        if (parent == current) {
            continue;
        }
        current = parent;
    }
}

void DataExchange::validate_with_callback(char const* name, bool (*validator)(void* user, View* view, std::string* message), void* user) {
    if (direction != DataExchangeDirection::validate || !valid) {
        return;
    }
    if (name == nullptr) {
        std::string message;
        if (validator(user, nullptr, &message)) {
            return;
        }
        warn("Input not valid", message);
        valid = false;
        return;
    }
    if (!targets_view(name)) {
        return;
    }
    auto view = window->find_view(name);
    if (view.get() == nullptr) {
        return;
    }
    std::string message;
    if (validator(user, view.get(), &message)) {
        return;
    }
    reject_input(*view.get(), message.c_str());
}

void DataExchange::report_validation(View* view, bool is_valid, char const* reason) {
    if (view == nullptr || !valid || is_valid) {
        return;
    }
    reject_input(*view, reason);
}

void DataExchange::validate_string_length_effect(char const* name, std::size_t minimum_length, bool trim_text) {
    if (!validates_view(name)) {
        return;
    }
    auto const view = window->find_view(name);
    if (view.get() == nullptr) {
        return;
    }
    auto length = std::size_t{0};
    if (trim_text) {
        auto text = view->wide_string_value();
        engine::trim_wide(text);
        length = text.size();
    } else {
        length = view->wide_string_value().size();
    }
    if (length >= minimum_length) {
        return;
    }
    reject_input(*view.get(), "Input does not have enough characters");
}

void DataExchange::validate_path_effect(char const* name, bool allows_blank, bool allows_protocol, bool allows_directories) {
    if (!validates_view(name)) {
        return;
    }
    auto const view = window->find_view(name);
    if (view.get() == nullptr) {
        return;
    }
    auto text = view->string_value();
    engine::trim(text);
    auto const is_valid_path = FilePath::validate_text(text.c_str(), allows_protocol, allows_directories);
    if (is_valid_path && (allows_blank || !engine::is_blank(text.c_str()))) {
        return;
    }
    reject_input(*view.get(), "Input is not a valid path");
}

namespace {
struct PathListRules {
    PathListFlag flags;
    std::int32_t minimum;
    std::int32_t maximum;
};

constexpr auto EXACT_COUNT_FLAGS = PathListFlag::allows_none | PathListFlag::exactly_minimum | PathListFlag::exactly_maximum;

constexpr std::int32_t DIRECTORY_COMPONENT_COUNT = 2;
}

bool DataExchange::validate_path_list_entries(void* rules_pointer, View* view, std::string* message) {
    auto const* const rules = static_cast<PathListRules const*>(rules_pointer);
    std::vector<FilePath> paths;
    parse_file_paths(view->string_value(), true, false, paths);
    auto const flags = rules->flags;
    auto const count = paths.size();
    auto const minimum = static_cast<std::size_t>(static_cast<std::int64_t>(rules->minimum));
    auto const maximum = static_cast<std::size_t>(static_cast<std::int64_t>(rules->maximum));
    if (has_flag(flags, EXACT_COUNT_FLAGS)) {
        auto const matches = (has_flag(flags, PathListFlag::exactly_minimum) && count == minimum) ||
                             (has_flag(flags, PathListFlag::exactly_maximum) && count == maximum);
        auto const accepted = matches || (has_flag(flags, PathListFlag::allows_none) && paths.empty());
        if (!accepted) {
            std::string options;
            if (has_flag(flags, PathListFlag::allows_none)) {
                options.append("0");
            }
            if (has_flag(flags, PathListFlag::exactly_minimum) && !(has_flag(flags, PathListFlag::allows_none) && rules->minimum == 0)) {
                if (!options.empty()) {
                    options.append(" or ");
                }
                options.append(std::to_string(rules->minimum));
            }
            if (has_flag(flags, PathListFlag::exactly_maximum) && !(has_flag(flags, PathListFlag::allows_none) && rules->minimum == 0) &&
                !(has_flag(flags, PathListFlag::exactly_minimum) && rules->maximum == rules->minimum)) {
                if (!options.empty()) {
                    options.append(" or ");
                }
                options.append(std::to_string(rules->maximum));
            }
            format_text(*message, "The path list must contain %s entries", options.c_str());
            return false;
        }
    } else {
        if (has_flag(flags, PathListFlag::at_least_minimum) && count < minimum) {
            format_text(*message, "The path list must not contain less than %d entries", rules->minimum);
            return false;
        }
        if (has_flag(flags, PathListFlag::at_most_maximum) && count > maximum) {
            format_text(*message, "The path list must not contain more than %d entries", rules->maximum);
            return false;
        }
    }
    if (has_flag(flags, PathListFlag::forbids_empty_items)) {
        for (auto const& path : paths) {
            if (path.text.empty()) {
                message->assign("Paths must not contain empty items");
                return false;
            }
        }
    }
    if (has_flag(flags, PathListFlag::forbids_locators)) {
        for (auto const& path : paths) {
            if (path.text[0] != '/' && path.protocol_separator() != -1) {
                message->assign("Paths must not contain locators");
                return false;
            }
        }
    }
    if (has_flag(flags, PathListFlag::forbids_directories)) {
        for (auto const& path : paths) {
            if (path.component_count() >= DIRECTORY_COMPONENT_COUNT) {
                message->assign("Paths must not contain directories");
                return false;
            }
        }
    }
    return true;
}

void DataExchange::validate_path_list_effect(char const* name, PathListFlag flags, std::int32_t minimum, std::int32_t maximum) {
    if (direction != DataExchangeDirection::validate) {
        return;
    }
    if (!targets_view(name)) {
        return;
    }
    PathListRules rules = {.flags = flags, .minimum = minimum, .maximum = maximum};
    validate_with_callback(name, &validate_path_list_entries, &rules);
}

void DataExchange::validate_integer_range_effect(char const* name, std::int32_t minimum, std::int32_t maximum, bool clamp) {
    if (!validates_view(name)) {
        return;
    }
    auto const view = window->find_view(name);
    if (view.get() == nullptr) {
        return;
    }
    auto const value = view->integer_value();
    if (value >= minimum && value <= maximum) {
        return;
    }
    reveal_view(view.get());
    std::string text;
    if (clamp) {
        format_text(text, "Input will be clamped to (%d .. %d)", minimum, maximum);
        warn("Input out of range", text);
        auto const limited = value > minimum ? (value < maximum ? value : maximum) : minimum;
        view->set_integer_value(limited);
    } else {
        format_text(text, "Input is out of range (%d .. %d)", minimum, maximum);
        warn("Input not valid", text);
        valid = false;
    }
    view->focus_invalid();
}

void DataExchange::validate_number_range_effect(char const* name, double minimum, double maximum, Converter const* converter) {
    if (!validates_view(name)) {
        return;
    }
    validate_number_range_effect(name, converter->convert(minimum), converter->convert(maximum));
}

void DataExchange::validate_number_range_effect(char const* name, double minimum, double maximum) {
    if (!validates_view(name)) {
        return;
    }
    auto const view = window->find_view(name);
    if (view.get() == nullptr) {
        return;
    }
    auto const value = view->numeric_value();
    auto const lower_margin = std::abs(minimum) * -RANGE_TOLERANCE;
    auto const lower_bound = minimum + lower_margin;
    auto const upper_margin = std::abs(maximum) * RANGE_TOLERANCE;
    auto const upper_bound = upper_margin + maximum;
    if (!(value < lower_bound) && !(value > upper_bound)) {
        auto const limited = value > minimum ? (value < maximum ? value : maximum) : minimum;
        view->set_numeric_value(limited);
        return;
    }
    NumericLocaleScope locale;
    reveal_view(view.get());
    std::string text;
    format_text(text, "Input is out of range (%g .. %g)", minimum, maximum);
    warn("Input not valid", text);
    view->focus_invalid();
    valid = false;
}

void DataExchange::validate_number_minimum_effect(char const* name, double minimum) {
    if (!validates_view(name)) {
        return;
    }
    auto const view = window->find_view(name);
    if (view.get() == nullptr) {
        return;
    }
    auto const value = view->numeric_value();
    auto const lower_margin = std::abs(minimum) * -RANGE_TOLERANCE;
    auto const lower_bound = minimum + lower_margin;
    if (!(value < lower_bound)) {
        auto const limited = value < minimum ? minimum : value;
        view->set_numeric_value(limited);
        return;
    }
    reveal_view(view.get());
    std::string text;
    format_text(text, "Input is too small (Mininum = %g)", minimum);
    warn("Input not valid", text);
    view->focus_invalid();
    valid = false;
}

void DataExchange::validate_not_zero_effect(char const* name) {
    validate_with_callback(
        name,
        [](void*, View* view, std::string* message) {
            if (view == nullptr) {
                return true;
            }
            auto const value = view->numeric_value();
            if (value != 0.0) {
                return true;
            }
            message->assign("Zero is not allowed");
            return false;
        },
        nullptr);
}

void DataExchange::validate_integer_not_zero_effect(char const* name) {
    validate_with_callback(
        name,
        [](void*, View* view, std::string* message) {
            if (view == nullptr) {
                return true;
            }
            auto const value = view->integer_value();
            if (value != 0) {
                return true;
            }
            message->assign("Zero is not allowed");
            return false;
        },
        nullptr);
}
}
