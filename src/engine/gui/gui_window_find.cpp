#include "engine/gui/border_view.hpp"
#include "engine/gui/button_view.hpp"
#include "engine/gui/canvas_view.hpp"
#include "engine/gui/check_box_view.hpp"
#include "engine/gui/color_field_view.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/image_map_view.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/label_view.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/gui/menu_bar_view.hpp"
#include "engine/gui/radio_button_group_view.hpp"
#include "engine/gui/scroll_view.hpp"
#include "engine/gui/slider_view.hpp"
#include "engine/gui/spin_button_view.hpp"
#include "engine/gui/splitter_view.hpp"
#include "engine/gui/tab_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/gui/tool_button_view.hpp"
#include "engine/gui/tree_view.hpp"
#include "engine/gui/view_iterator_callback.hpp"
#include "engine/gui/view_searcher.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/settings_support.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace engine::gui {

template <typename Typed, Typed* (View::*cast)()>
IntrusivePointer<Typed> Window::find_typed_view(char const* identifier) const {
    IntrusivePointer<Typed> result;
    ViewSearcher searcher(identifier);
    root_view->iterate(&searcher);
    auto const view = searcher.found_view;
    if (view == nullptr) {
        return result;
    }
    auto* typed = (view.get()->*cast)();
    if (typed != nullptr) {
        result = IntrusivePointer<Typed>::retained(typed);
    }
    return result;
}

IntrusivePointer<ButtonView> Window::find_button_view(char const* identifier) const {
    return find_typed_view<ButtonView, &View::as_button_view>(identifier);
}

IntrusivePointer<ImageView> Window::find_image_view(char const* identifier) const {
    return find_typed_view<ImageView, &View::as_image_view>(identifier);
}

IntrusivePointer<ToolButtonView> Window::find_tool_button_view(char const* identifier) const {
    return find_typed_view<ToolButtonView, &View::as_tool_button_view>(identifier);
}

IntrusivePointer<ImageMapView> Window::find_image_map_view(char const* identifier) const {
    return find_typed_view<ImageMapView, &View::as_image_map_view>(identifier);
}

IntrusivePointer<ListView> Window::find_list_view(char const* identifier) const {
    return find_typed_view<ListView, &View::as_list_view>(identifier);
}

IntrusivePointer<ComboBoxView> Window::find_combo_box_view(char const* identifier) const {
    return find_typed_view<ComboBoxView, &View::as_combo_box_view>(identifier);
}

IntrusivePointer<TextFieldView> Window::find_text_field_view(char const* identifier) const {
    return find_typed_view<TextFieldView, &View::as_text_field_view>(identifier);
}

IntrusivePointer<CanvasView> Window::find_canvas_view(char const* identifier) const {
    return find_typed_view<CanvasView, &View::as_canvas_view>(identifier);
}

IntrusivePointer<SpinButtonView> Window::find_spin_button_view(char const* identifier) const {
    return find_typed_view<SpinButtonView, &View::as_spin_button_view>(identifier);
}

IntrusivePointer<ColorFieldView> Window::find_color_field_view(char const* identifier) const {
    return find_typed_view<ColorFieldView, &View::as_color_field_view>(identifier);
}

IntrusivePointer<TabView> Window::find_tab_view(char const* identifier) const {
    return find_typed_view<TabView, &View::as_tab_view>(identifier);
}

IntrusivePointer<MenuBarView> Window::find_menu_bar_view(char const* identifier) const {
    return find_typed_view<MenuBarView, &View::as_menu_bar_view>(identifier);
}

IntrusivePointer<TreeView> Window::find_tree_view(char const* identifier) const {
    return find_typed_view<TreeView, &View::as_tree_view>(identifier);
}

IntrusivePointer<SliderView> Window::find_slider_view(char const* identifier) const {
    return find_typed_view<SliderView, &View::as_slider_view>(identifier);
}

IntrusivePointer<CheckBoxView> Window::find_check_box_view(char const* identifier) const {
    return find_typed_view<CheckBoxView, &View::as_check_box_view>(identifier);
}

IntrusivePointer<RadioButtonGroupView> Window::find_radio_button_group_view(char const* identifier) const {
    return find_typed_view<RadioButtonGroupView, &View::as_radio_button_group_view>(identifier);
}

IntrusivePointer<BorderView> Window::find_border_view(char const* identifier) const {
    return find_typed_view<BorderView, &View::as_border_view>(identifier);
}

IntrusivePointer<ScrollView> Window::find_scroll_view(char const* identifier) const {
    return find_typed_view<ScrollView, &View::as_scroll_view>(identifier);
}

IntrusivePointer<LabelView> Window::find_label_view(char const* identifier) const {
    return find_typed_view<LabelView, &View::as_label_view>(identifier);
}

IntrusivePointer<SplitterView> Window::find_splitter_view(char const* identifier) const {
    return find_typed_view<SplitterView, &View::as_splitter_view>(identifier);
}

IntrusivePointer<HTMLView> Window::find_html_view(char const* identifier) const {
    return find_typed_view<HTMLView, &View::as_html_view>(identifier);
}

template <typename Operation>
bool Window::with_view(char const* name, Operation operation) const {
    ViewSearcher searcher(name);
    root_view->iterate(&searcher);
    auto const view = searcher.found_view;
    if (view == nullptr) {
        return false;
    }
    operation(view.get());
    return true;
}

bool Window::set_view_numeric(char const* name, double value) {
    return with_view(name, [value](View* view) {
        view->set_numeric_value(value);
    });
}

bool Window::set_view_boolean(char const* name, bool value) {
    return with_view(name, [value](View* view) {
        view->set_boolean_value(value);
    });
}

bool Window::set_view_integer(char const* name, std::int32_t value) {
    return with_view(name, [value](View* view) {
        view->set_integer_value(value);
    });
}

bool Window::set_view_string(char const* name, char const* value) {
    return with_view(name, [value](View* view) { view->set_string_value_checked(value); });
}

bool Window::set_view_text(char const* name, char const* text) {
    return with_view(name, [text](View* view) { view->set_text(text); });
}

bool Window::set_view_text_string(char const* name, std::string const* text) {
    return with_view(name, [text](View* view) { view->set_text(text->c_str()); });
}

bool Window::set_view_color(char const* name, std::uint32_t color) {
    return with_view(name, [color](View* view) { view->set_foreground_color(color); });
}

bool Window::set_view_tooltip(char const* name, char const* tooltip) {
    return with_view(name, [tooltip](View* view) {
        std::string text(tooltip);
        view->swap_tooltip(text);
    });
}

bool Window::get_view_numeric(char const* name, double* value) const {
    return with_view(name, [value](View* view) {
        *value = view->numeric_value();
    });
}

bool Window::get_view_integer(char const* name, std::int32_t* value) const {
    return with_view(name, [value](View* view) {
        *value = view->integer_value();
    });
}

bool Window::get_view_boolean(char const* name, bool* value) const {
    return with_view(name, [value](View* view) { *value = view->boolean_value(); });
}

bool Window::get_view_color(char const* name, std::uint32_t* color) const {
    return with_view(name, [color](View* view) { *color = view->foreground_color; });
}

bool Window::get_view_string(char const* name, std::string* value) const {
    return with_view(name, [value](View* view) { *value = view->string_value(); });
}


void Window::set_view_path(char const* name, FilePath const& base, FilePath const& value, bool via_original_relative, bool allows_parent_steps) {
    FilePath relative;
    if (via_original_relative) {
        base.relative_path_via_original(value, relative);
    } else if (!base.make_relative_checked(value, relative, allows_parent_steps)) {
        return;
    }
    std::string text;
    relative.get_text(text);
    set_view_string(name, text.c_str());
}

void Window::get_view_path(char const* name, FilePath const& base, FilePath* value) const {
    std::string text;
    get_view_string(name, &text);
    FilePath typed;
    typed.set_text(text.c_str());
    base.resolve_relative(typed, *value);
}

void Window::set_view_path_list(char const* name, FilePath const& base, std::span<FilePath const> values, bool via_original_relative,
                                bool allows_parent_steps) {
    std::vector<FilePath> relative(values.size());
    if (via_original_relative) {
        for (std::size_t index = 0; index != values.size(); ++index) {
            base.relative_path_via_original(values[index], relative[index]);
        }
    } else {
        auto converted = true;
        for (std::size_t index = 0; index != values.size(); ++index) {
            if (converted) {
                converted = base.make_relative_checked(values[index], relative[index], allows_parent_steps);
            }
        }
        if (!converted) {
            return;
        }
    }
    std::string text;
    if (!relative.empty()) {
        join_file_paths(relative.size(), relative.data(), true, text);
    }
    set_view_string(name, text.c_str());
}

void Window::get_view_path_list(char const* name, FilePath const& base, std::vector<FilePath>* paths) const {
    std::string text;
    get_view_string(name, &text);
    base.resolve_relative_paths(text.c_str(), true, *paths);
}

void Window::set_view_image(JobState& job, char const* name, FilePath const& path, bool alpha_blending) {
    auto view = find_image_view(name);
    if (view.get() == nullptr) {
        return;
    }
    if (path.text.empty()) {
        view->set_image(nullptr);
        return;
    }
    if (view->load_path_image(job, path)) {
        view->set_alpha_blending(alpha_blending);
        return;
    }
    view->load_path_image(job, FilePath("base:data/icons/document_notfound.png"));
}
}
