#include "engine/gui/gui_view_loader.hpp"

#include "engine/gui/border_view.hpp"
#include "engine/gui/button_view.hpp"
#include "engine/gui/canvas_view.hpp"
#include "engine/gui/check_box_view.hpp"
#include "engine/gui/color_field_view.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/grid_view.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_combo_box_view.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_view_dispatch.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/horizontal_line_view.hpp"
#include "engine/gui/image_map_view.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/label_view.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/gui/menu_bar_view.hpp"
#include "engine/gui/progress_view.hpp"
#include "engine/gui/radio_button_group_view.hpp"
#include "engine/gui/radio_button_view.hpp"
#include "engine/gui/scroll_view.hpp"
#include "engine/gui/slider_view.hpp"
#include "engine/gui/spin_button_view.hpp"
#include "engine/gui/splitter_view.hpp"
#include "engine/gui/tab_view.hpp"
#include "engine/gui/table_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/gui/tool_button_view.hpp"
#include "engine/gui/tree_view.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/string_tools.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>

namespace engine::gui {

namespace {

constexpr std::array SHORTCUT_KEY_TAGS = {"shortcutkey1", "shortcutkey2", "shortcutkey3"};
constexpr std::uint8_t SHORTCUT_KEY_INDEX_BIAS = 0x80;
constexpr std::uint32_t SHORTCUT_KEY_COUNT = 0xaf;

template <typename Derived>
void adopt_view(IntrusivePointer<View>& view, IntrusivePointer<Derived>&& created) {
    view = IntrusivePointer<View>{created.release_ownership()};
}

template <typename Derived>
void assign_created_view(IntrusivePointer<View>& view, IntrusivePointer<Derived> const& created) {
    View* replacement = created.get();
    if (replacement != view.get()) {
        view = IntrusivePointer<View>::retained(replacement);
    }
}

bool create_typed_view(std::string const& type, JobState& job, FilePath const& path, XMLTagElement* element, IntrusivePointer<View>& view) {
    if (string_equals(type, "buttonview")) {
        adopt_view(view, create_button_view());
        return true;
    }
    if (string_equals(type, "toolbuttonview")) {
        IntrusivePointer<ToolButtonView> created{new ToolButtonView()};
        std::string toggle_mode;
        if (element->get_attribute("togglemode", toggle_mode)) {
            created->toggles = is_true(toggle_mode);
        }
        adopt_view(view, std::move(created));
        return true;
    }
    if (string_equals(type, "labelview")) {
        auto created = create_label_view();
        assign_created_view(view, created);
        return load_label_view_attributes(job, path, element, created.get());
    }
    if (string_equals(type, "menubarview")) {
        adopt_view(view, IntrusivePointer<MenuBarView>{new MenuBarView()});
        return true;
    }
    if (string_equals(type, "tabview")) {
        IntrusivePointer<TabView> created{new TabView()};
        assign_view_reference(view, created);
        std::int32_t offset = 0;
        if (element->get_int32_attribute("taboffsetx", offset)) {
            offset = scaled(offset);
            created->set_tab_scroll_offset(offset);
        }
        return true;
    }
    if (string_equals(type, "imageview")) {
        std::uint32_t const flags = 0;
        auto created = create_image_view(flags);
        assign_view_reference(view, created);
        load_image_view_attributes(job, path, element, created.get());
        return true;
    }
    if (string_equals(type, "imagemapview")) {
        IntrusivePointer<ImageMapView> created{new ImageMapView()};
        assign_view_reference(view, created);
        load_image_view_attributes(job, path, element, created.get());
        return true;
    }
    if (string_equals(type, "sliderview")) {
        auto created = create_slider_view();
        assign_view_reference(view, created);
        load_slider_view_attributes(job, path, element, created.get());
        return true;
    }
    if (string_equals(type, "textfieldview")) {
        std::uint32_t const flags = 0;
        auto created = create_text_field_view(flags, TextFieldValueType::plain);
        assign_view_reference(view, created);
        load_text_field_view_attributes(job, path, element, created.get());
        return true;
    }
    if (string_equals(type, "spinbuttonview")) {
        IntrusivePointer<SpinButtonView> created{new SpinButtonView()};
        assign_view_reference(view, created);
        std::string value;
        if (element->get_attribute("intvaluebuddy", value)) {
            created->set_buddy_identifier(value.c_str());
        }
        return true;
    }
    if (string_equals(type, "checkboxview")) {
        auto created = create_check_box_view();
        assign_created_view(view, created);
        return true;
    }
    if (string_equals(type, "radiobuttonview")) {
        adopt_view(view, IntrusivePointer<RadioButtonView>{new RadioButtonView()});
        return true;
    }
    if (string_equals(type, "radiobuttongroupview")) {
        adopt_view(view, IntrusivePointer<RadioButtonGroupView>{new RadioButtonGroupView()});
        return true;
    }
    if (string_equals(type, "scrollview")) {
        auto created = create_scroll_view();
        assign_view_reference(view, created);
        std::string value;
        if (element->get_attribute("horzalwaysvisible", value)) {
            created->set_always_horizontal(is_true(value));
        }
        if (element->get_attribute("vertalwaysvisible", value)) {
            created->set_always_vertical(is_true(value));
        }
        if (element->get_attribute("processkeyboardscroll", value)) {
            created->keyboard_scrolling = is_true(value);
        }
        return true;
    }
    if (string_equals(type, "comboboxview")) {
        adopt_view(view, create_combo_box_view());
        return true;
    }
    if (string_equals(type, "listview")) {
        auto const options = ListFlag::single_selection;
        IntrusivePointer<ListView> created{new ListView(options)};
        assign_view_reference(view, created);
        load_list_view_attributes(job, path, element, created.get());
        return true;
    }
    if (string_equals(type, "treeview")) {
        bool const option = false;
        IntrusivePointer<TreeView> created{new TreeView(SelectMode::single, option)};
        assign_view_reference(view, created);
        load_tree_view_attributes(job, path, element, created.get());
        return true;
    }
    if (string_equals(type, "tableview")) {
        adopt_view(view, IntrusivePointer<TableView>{new TableView()});
        return true;
    }
    if (string_equals(type, "progressview")) {
        auto created = create_progress_view(false);
        assign_view_reference(view, created);
        return true;
    }
    if (string_equals(type, "borderview")) {
        auto created = create_border_view();
        assign_view_reference(view, created);
        load_border_view_attributes(job, path, element, created.get());
        return true;
    }
    if (string_equals(type, "horizontallineview")) {
        auto created = create_horizontal_line_view();
        assign_view_reference(view, created);
        return true;
    }
    if (string_equals(type, "colorfieldview")) {
        auto created = create_color_field_view();
        bool shows_tooltip_from_color = false;
        if (element->get_bool_attribute("autotooltipfromcolor", shows_tooltip_from_color)) {
            created->set_shows_tooltip_from_color(shows_tooltip_from_color);
        }
        adopt_view(view, std::move(created));
        return true;
    }
    if (string_equals(type, "canvasview")) {
        adopt_view(view, create_canvas_view());
        return true;
    }
    if (string_equals(type, "splitterview")) {
        auto created = create_splitter_view();
        assign_view_reference(view, created);
        return true;
    }
    if (string_equals(type, "htmlview")) {
        auto created = create_html_view();
        assign_view_reference(view, created);
        return true;
    }
    if (string_equals(type, "gridview")) {
        IntrusivePointer<GridView> created{new GridView()};
        assign_view_reference(view, created);
        std::int32_t columns = 0;
        if (element->get_int32_attribute("columns", columns)) {
            created->set_column_count(columns > 1 ? columns : 1);
        }
        return true;
    }
    if (string_equals(type, "view")) {
        adopt_view(view, create_plain_view());
        std::int32_t size = 0;
        if (element->get_int32_attribute("preferredwidth", size)) {
            size = scaled(size);
            auto const width = size > 0 ? size : 0;
            view->set_preferred_size(width, view->preferred_size.height);
        }
        if (element->get_int32_attribute("preferredheight", size)) {
            size = scaled(size);
            auto const width = view->preferred_size.width;
            view->set_preferred_size(width, size > 0 ? size : 0);
        }
        return true;
    }
    job.add_path_error_formatted(path, "%s", ("View unknown type error '" + type + "'").c_str());
    return false;
}

struct ViewPlacement {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t width = 0;
    std::int32_t height = 0;
    bool has_width = false;
    bool has_height = false;
    bool sticky_left = false;
    bool sticky_right = false;
    bool sticky_top = false;
    bool sticky_bottom = false;
    std::int32_t left_border = 0;
    std::int32_t right_border = 0;
    std::int32_t top_border = 0;
    std::int32_t bottom_border = 0;

    static ViewPlacement read(XMLTagElement const* element, std::string& value);

private:
    static bool read_flag(XMLTagElement const* element, char const* name, std::string& value);
    static bool read_scaled(XMLTagElement const* element, char const* name, std::string& value, std::int32_t& result);
};

bool ViewPlacement::read_flag(XMLTagElement const* element, char const* name, std::string& value) {
    if (!element->get_attribute(name, value)) {
        return false;
    }
    return is_true(value);
}

bool ViewPlacement::read_scaled(XMLTagElement const* element, char const* name, std::string& value, std::int32_t& result) {
    if (!element->get_attribute(name, value)) {
        return false;
    }
    result = to_int32(value.c_str());
    scale_value(result, result);
    return true;
}

ViewPlacement ViewPlacement::read(XMLTagElement const* element, std::string& value) {
    ViewPlacement placement;
    read_scaled(element, "x", value, placement.x);
    read_scaled(element, "y", value, placement.y);
    placement.has_width = read_scaled(element, "w", value, placement.width);
    placement.has_height = read_scaled(element, "h", value, placement.height);
    placement.sticky_left = read_flag(element, "stickyleft", value);
    placement.sticky_right = read_flag(element, "stickyright", value);
    placement.sticky_top = read_flag(element, "stickytop", value);
    placement.sticky_bottom = read_flag(element, "stickybottom", value);
    read_scaled(element, "stickyleftborder", value, placement.left_border);
    read_scaled(element, "stickyrightborder", value, placement.right_border);
    read_scaled(element, "stickytopborder", value, placement.top_border);
    read_scaled(element, "stickybottomborder", value, placement.bottom_border);
    return placement;
}

bool build_view(JobState& job, FilePath const& path, XMLTagElement* element, View* parent, RefObject* object_callback,
                std::string& value, std::string& type, IntrusivePointer<View>& view) {
    if (!element->get_attribute("type", type)) {
        job.add_path_error_formatted(path, "%s", "View tag attribute error");
        return false;
    }
    auto placement = ViewPlacement::read(element, value);
    auto const loaded = create_typed_view(type, job, path, element, view);
    auto* created = view.get();
    if (created == nullptr || !loaded) {
        return loaded;
    }
    if (!placement.has_width) {
        placement.width = created->rect.width >= 1 ? created->rect.width : created->default_size.width;
    }
    if (!placement.has_height) {
        placement.height = created->rect.height >= 1 ? created->rect.height : created->default_size.height;
    }
    if (!load_view_properties(job, path, element, created, object_callback)) {
        return false;
    }
    if (view.get() != nullptr) {
        auto* splitter = view->as_splitter_view();
        if (splitter != nullptr) {
            load_splitter_view_attributes(job, path, element, splitter);
        }
    }
    {
        auto const child = IntrusivePointer<View>::retained(view.get());
        parent->add_child_view(&child);
    }
    Rect const area = {.x = placement.x, .y = placement.y, .width = placement.width, .height = placement.height};
    view->set_rect(&area);
    auto* placed = view.get();
    Attachment attachment{.left = placement.sticky_left,
                          .right = placement.sticky_right,
                          .top = placement.sticky_top,
                          .bottom = placement.sticky_bottom,
                          .left_margin = placement.left_border,
                          .right_margin = placement.right_border,
                          .top_margin = placement.top_border,
                          .bottom_margin = placement.bottom_border};
    placed->set_attachment(attachment);
    return true;
}

bool required_text(JobState& job, FilePath const& path, std::string const* text) {
    if (text == nullptr) {
        job.add_path_error_formatted(path, "%s", "No text found");
        return false;
    }
    return true;
}

bool load_view_child(JobState& job, FilePath const& path, XMLTagElement* child, View* view, RefObject* object_callback,
                     std::string& value) {
    auto const& name = child->name;
    if (string_equals(name, "view")) {
        return create_view(job, path, child, view, object_callback);
    }
    if (string_equals(name, "title")) {
        if (auto const* text = child->text(); text != nullptr) {
            view->set_text(text->c_str());
        }
        return true;
    }
    if (string_equals(name, "stringvalue")) {
        if (auto const* text = child->text(); text != nullptr) {
            view->set_string_value_checked(text->c_str());
        }
        return true;
    }
    if (string_equals(name, "boolvalue")) {
        auto const* text = child->text();
        view->set_boolean_value(text != nullptr ? is_true(*text) : false);
        return true;
    }
    if (string_equals(name, "intvalue")) {
        auto const* text = child->text();
        view->set_integer_value(text != nullptr ? to_int32(text->c_str()) : 0);
        return true;
    }
    if (string_equals(name, "tooltip")) {
        if (auto const* text = child->text(); text != nullptr) {
            view->set_tooltip(*text);
        }
        return true;
    }
    if (string_equals(name, "enabled")) {
        auto const* text = child->text();
        if (!required_text(job, path, text)) {
            return false;
        }
        view->set_enabled(is_true(*text));
        return true;
    }
    if (string_equals(name, "visible")) {
        auto const* text = child->text();
        if (!required_text(job, path, text)) {
            return false;
        }
        view->set_visible(is_true(*text));
        return true;
    }
    if (string_equals(name, "autolocalized")) {
        auto const* text = child->text();
        if (!required_text(job, path, text)) {
            return false;
        }
        view->set_localized(is_true(*text));
        return true;
    }
    if (string_equals(name, "disabledhint")) {
        if (auto const* text = child->text(); text != nullptr) {
            view->set_disabled_message(text->c_str());
        }
        return true;
    }
    if (string_equals(name, "customfocusorderpos")) {
        Point position;
        if (child->get_int32_attribute("x", position.x) && child->get_int32_attribute("y", position.y)) {
            view->has_focus_position = true;
            view->focus_position = {.x = scaled(position.x), .y = scaled(position.y)};
        }
        return true;
    }
    if (string_equals(name, "event")) {
        if (!child->get_attribute("baseid", value)) {
            job.add_path_error_formatted(path, "%s", "event attribute error");
            return false;
        }
        view->set_identifier_string(value);
        view->set_event_callback_object(object_callback);
        return true;
    }
    for (std::size_t index = 0; index < SHORTCUT_KEY_TAGS.size(); ++index) {
        if (!child->has_name(SHORTCUT_KEY_TAGS[index])) {
            continue;
        }
        if (auto const* text = child->text(); text != nullptr) {
            std::uint8_t key_code = 0;
            for (std::uint32_t code = 0; code != SHORTCUT_KEY_COUNT; ++code) {
                auto const* identifier = shortcut_key_identifier(static_cast<std::uint8_t>(code));
                if (identifier != nullptr && std::strcmp(identifier, text->c_str()) == 0) {
                    key_code = static_cast<std::uint8_t>(code);
                    break;
                }
            }
            view->shortcut_keys[index] = key_code;
        }
        return true;
    }
    report_unexpected_tag(job, path, child);
    return false;
}

}

bool create_view(JobState& job, FilePath const& path, XMLTagElement* element, View* parent, RefObject* object_callback) {
    std::string value;
    std::string type;
    IntrusivePointer<View> view;
    return build_view(job, path, element, parent, object_callback, value, type, view);
}

bool load_view_properties(JobState& job, FilePath const& path, XMLTagElement* element, View* view, RefObject* object_callback) {
    std::string value;
    if (element->get_attribute("layout", value)) {
        std::string text;
        path.get_text(text);
        add_job_warning_formatted(job, "%s: 'layout' attribute deprecated, use 'style' attribute instead", text.c_str());
    }
    if (element->get_attribute("style", value)) {
        view->set_skin_style_name(value);
    }
    if (element->get_attribute("default", value)) {
        view->set_default_button(is_true(value));
    }
    if (element->get_attribute("nofocusonclick", value)) {
        view->set_focuses_on_click(!is_true(value));
    }
    auto children = element->tag_elements();
    auto loaded = true;
    for (auto* child = children.next(); child != nullptr && loaded; child = children.next()) {
        loaded = load_view_child(job, path, child, view, object_callback, value);
    }
    return loaded;
}

bool load_image_view_attributes(JobState&, FilePath const&, XMLTagElement* element, ImageView* view) {
    std::string value;
    if (element->get_attribute("keepproportions", value)) {
        view->set_keep_proportions(is_true(value));
    }
    if (element->get_attribute("mouseevents", value)) {
        view->set_mouse_events(is_true(value));
    }
    if (element->get_attribute("lowqualityscale", value)) {
        view->set_low_quality_scale(is_true(value));
    }
    if (element->get_attribute("repeatmode", value)) {
        view->set_repeat_mode(is_true(value));
    }
    return true;
}

bool load_label_view_attributes(JobState& job, FilePath const& path, XMLTagElement* element, LabelView* view) {
    std::string value;
    auto valid = true;
    if (element->get_attribute("halign", value)) {
        if (value == "left") {
            view->set_horizontal_alignment(LabelAlignment::start);
        } else if (value == "center") {
            view->set_horizontal_alignment(LabelAlignment::fill);
        } else if (value == "right") {
            view->set_horizontal_alignment(LabelAlignment::end);
        } else {
            job.add_path_error_formatted(path, "%s", "Label view attribute error");
            valid = false;
            view->set_horizontal_alignment(LabelAlignment::start);
        }
    }
    if (element->get_attribute("valign", value)) {
        if (value == "top") {
            view->set_vertical_alignment(LabelAlignment::start);
        } else if (value == "middle") {
            view->set_vertical_alignment(LabelAlignment::fill);
        } else if (value == "bottom") {
            view->set_vertical_alignment(LabelAlignment::end);
        } else {
            job.add_path_error_formatted(path, "%s", "Label view attribute error");
            valid = false;
            view->set_vertical_alignment(LabelAlignment::start);
        }
    }
    if (element->get_attribute("font", value) && !value.empty()) {
        view->set_font(value.c_str());
    }
    if (element->get_attribute("enabletooltip", value)) {
        view->hover_highlight = is_true(value);
    }
    return valid;
}

bool load_splitter_view_attributes(JobState&, FilePath const&, XMLTagElement* element, SplitterView* view) {
    std::int32_t mode = 0;
    if (element->get_int32_attribute("splittermode", mode)) {
        view->set_mode(static_cast<SplitterMode>(mode));
    }
    double fraction = 0.0;
    auto const has_horizontal = element->get_double_attribute("splitx", fraction);
    auto const horizontal = has_horizontal ? static_cast<float>(fraction) : -1.0f;
    auto const has_vertical = element->get_double_attribute("splity", fraction);
    auto const vertical = has_vertical ? static_cast<float>(fraction) : -1.0f;
    if (horizontal == -1.0f && vertical == -1.0f) {
        return true;
    }
    auto const applied_horizontal = horizontal == -1.0f ? view->split_fraction_x : horizontal;
    auto const applied_vertical = vertical == -1.0f ? view->split_fraction_y : vertical;
    view->set_split_fractions(applied_horizontal, applied_vertical);
    return true;
}

bool load_list_view_attributes(JobState&, FilePath const&, XMLTagElement* element, ListView* view) {
    std::string value;
    auto insets = view->item_insets;
    if (element->get_attribute("wideselection", value)) {
        view->set_wide_selection(is_true(value));
    }
    if (element->get_attribute("eleminsettop", value)) {
        auto const parsed = to_int32(value.c_str());
        insets.top = scaled(parsed > 0 ? parsed : 0);
    }
    if (element->get_attribute("eleminsetbottom", value)) {
        auto const parsed = to_int32(value.c_str());
        insets.bottom = scaled(parsed > 0 ? parsed : 0);
    }
    if (element->get_attribute("eleminsetleft", value)) {
        auto const parsed = to_int32(value.c_str());
        insets.left = scaled(parsed > 0 ? parsed : 0);
    }
    if (element->get_attribute("eleminsetright", value)) {
        auto const parsed = to_int32(value.c_str());
        insets.right = scaled(parsed > 0 ? parsed : 0);
    }
    if (element->get_attribute("horizontal", value)) {
        view->set_horizontal(is_true(value));
    }
    if (element->get_attribute("selectmode", value)) {
        auto mode = SelectMode::single;
        if (compare_case_insensitive_utf8(value.c_str(), "single") != 0) {
            mode = compare_case_insensitive_utf8(value.c_str(), "multiple") == 0 ? SelectMode::multiple : SelectMode::none;
        }
        view->set_selection_mode(mode);
    }
    view->set_item_insets(&insets);
    return true;
}

bool load_tree_view_attributes(JobState&, FilePath const&, XMLTagElement* element, TreeView* view) {
    std::string value;
    if (element->get_attribute("selectmode", value)) {
        auto mode = SelectMode::single;
        if (compare_case_insensitive_utf8(value.c_str(), "single") != 0) {
            if (compare_case_insensitive_utf8(value.c_str(), "multiple") == 0) {
                mode = SelectMode::multiple;
            } else {
                mode = compare_case_insensitive_utf8(value.c_str(), "custom") == 0 ? SelectMode::custom : SelectMode::none;
            }
        }
        view->set_select_mode(mode);
    }
    if (element->get_attribute("rootalwaysopen", value) && is_true(value)) {
        view->set_root_always_open(true);
    }
    return true;
}

bool load_border_view_attributes(JobState&, FilePath const&, XMLTagElement* element, BorderView* view) {
    std::string value;
    if (element->get_attribute("contentwidth", value)) {
        auto const width = scaled(to_int32(value.c_str()));
        if (element->get_attribute("contentheight", value)) {
            auto const height = scaled(to_int32(value.c_str()));
            view->set_content_size(width, height);
        }
    }
    if (element->get_attribute("borderstyle", value)) {
        to_lower(value);
        BorderType style = BorderType::normal;
        if (string_equals(value, "normalwithtitle")) {
            style = BorderType::normal_with_title;
        } else if (string_equals(value, "small")) {
            style = BorderType::small;
        } else if (string_equals(value, "smallwithtitle")) {
            style = BorderType::small_with_title;
        }
        view->set_border_type(style);
    }
    return true;
}

bool load_text_field_view_attributes(JobState&, FilePath const&, XMLTagElement* element, TextFieldView* view) {
    std::string value;
    if (element->get_attribute("readonly", value)) {
        view->set_read_only(is_true(value));
    }
    if (element->get_attribute("floatmode", value) && is_true(value)) {
        view->set_value_type(TextFieldValueType::number);
    }
    if (element->get_attribute("intmode", value) && is_true(value)) {
        view->set_value_type(TextFieldValueType::integer);
    }
    if (element->get_attribute("alignright", value)) {
        view->set_right_aligned(is_true(value));
    }
    if (element->get_attribute("multiline", value) && is_true(value)) {
        view->set_value_type(TextFieldValueType::multiline);
    }
    if (element->get_attribute("autowrap", value)) {
        view->set_automatic_wrapping(is_true(value));
    }
    if (element->get_attribute("nofocuspossible", value)) {
        view->set_focus_impossible(is_true(value));
    }
    if (element->get_attribute("border", value)) {
        view->set_border_visible(is_true(value));
    }
    return true;
}

template <typename Derived>
IntrusivePointer<View>& assign_view_reference(IntrusivePointer<View>& target, IntrusivePointer<Derived> const& source) {
    assign_created_view(target, source);
    return target;
}

template IntrusivePointer<View>& assign_view_reference<BorderView>(IntrusivePointer<View>&, IntrusivePointer<BorderView> const&);
template IntrusivePointer<View>& assign_view_reference<HorizontalLineView>(IntrusivePointer<View>&, IntrusivePointer<HorizontalLineView> const&);
template IntrusivePointer<View>& assign_view_reference<TextFieldView>(IntrusivePointer<View>&, IntrusivePointer<TextFieldView> const&);
template IntrusivePointer<View>& assign_view_reference<ImageView>(IntrusivePointer<View>&, IntrusivePointer<ImageView> const&);
template IntrusivePointer<View>& assign_view_reference<ImageMapView>(IntrusivePointer<View>&, IntrusivePointer<ImageMapView> const&);
template IntrusivePointer<View>& assign_view_reference<ScrollView>(IntrusivePointer<View>&, IntrusivePointer<ScrollView> const&);
template IntrusivePointer<View>& assign_view_reference<ListView>(IntrusivePointer<View>&, IntrusivePointer<ListView> const&);
template IntrusivePointer<View>& assign_view_reference<TabView>(IntrusivePointer<View>&, IntrusivePointer<TabView> const&);
template IntrusivePointer<View>& assign_view_reference<SliderView>(IntrusivePointer<View>&, IntrusivePointer<SliderView> const&);
template IntrusivePointer<View>& assign_view_reference<SpinButtonView>(IntrusivePointer<View>&, IntrusivePointer<SpinButtonView> const&);
template IntrusivePointer<View>& assign_view_reference<ProgressView>(IntrusivePointer<View>&, IntrusivePointer<ProgressView> const&);
template IntrusivePointer<View>& assign_view_reference<TreeView>(IntrusivePointer<View>&, IntrusivePointer<TreeView> const&);
template IntrusivePointer<View>& assign_view_reference<SplitterView>(IntrusivePointer<View>&, IntrusivePointer<SplitterView> const&);
template IntrusivePointer<View>& assign_view_reference<HTMLView>(IntrusivePointer<View>&, IntrusivePointer<HTMLView> const&);
template IntrusivePointer<View>& assign_view_reference<GridView>(IntrusivePointer<View>&, IntrusivePointer<GridView> const&);

char const* shortcut_key_identifier(std::uint8_t code) {
    static constexpr std::array<char const*, 0x100> IDENTIFIERS = {
        "nl3d.key.ctrl", "nl3d.key.alt", "nl3d.key.shift", "nl3d.key.up", "nl3d.key.down", "nl3d.key.left", "nl3d.key.right", "nl3d.key.pageup",
        "nl3d.key.pagedown", "nl3d.key.f1", "nl3d.key.f2", "nl3d.key.f3", "nl3d.key.f4", "nl3d.key.f5", "nl3d.key.f6", "nl3d.key.f7",
        "nl3d.key.f8", "nl3d.key.f9", "nl3d.key.f10", "nl3d.key.f11", "nl3d.key.f12", nullptr, nullptr, nullptr,
        "nl3d.key.num0", "nl3d.key.num1", "nl3d.key.num2", "nl3d.key.num3", "nl3d.key.num4", "nl3d.key.num5", "nl3d.key.num6", "nl3d.key.num7",
        "nl3d.key.num8", "nl3d.key.num9", "nl3d.key.numperiod", "nl3d.key.numplus", "nl3d.key.numminus", "nl3d.key.nummul", "nl3d.key.numdiv", "nl3d.key.capslock",
        "nl3d.key.numlock", "nl3d.key.insert", "nl3d.key.numequal", "nl3d.key.leftwin", "nl3d.key.rightwin", "nl3d.key.menu", "nl3d.key.cmd", nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, "nl3d.key.esc", "nl3d.key.enter", "nl3d.key.return", "nl3d.key.tab", "nl3d.key.backspace", "nl3d.key.home", "nl3d.key.end",
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        "nl3d.key.space", nullptr, nullptr, "nl3d.key.count", nullptr, nullptr, nullptr, "nl3d.key.quote",
        nullptr, nullptr, nullptr, "nl3d.key.plus", "nl3d.key.comma", "nl3d.key.minus", "nl3d.key.period", "nl3d.key.slash",
        "nl3d.key.0", "nl3d.key.1", "nl3d.key.2", "nl3d.key.3", "nl3d.key.4", "nl3d.key.5", "nl3d.key.6", "nl3d.key.7",
        "nl3d.key.8", "nl3d.key.9", nullptr, "nl3d.key.semicolon", "nl3d.key.less", "nl3d.key.equal", "nl3d.key.greater", nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        nullptr, nullptr, nullptr, "nl3d.key.leftbracket", "nl3d.key.backslash", "nl3d.key.rightbracket", "nl3d.key.acccir", nullptr,
        "nl3d.key.backquote", "nl3d.key.a", "nl3d.key.b", "nl3d.key.c", "nl3d.key.d", "nl3d.key.e", "nl3d.key.f", "nl3d.key.g",
        "nl3d.key.h", "nl3d.key.i", "nl3d.key.j", "nl3d.key.k", "nl3d.key.l", "nl3d.key.m", "nl3d.key.n", "nl3d.key.o",
        "nl3d.key.p", "nl3d.key.q", "nl3d.key.r", "nl3d.key.s", "nl3d.key.t", "nl3d.key.u", "nl3d.key.v", "nl3d.key.w",
        "nl3d.key.x", "nl3d.key.y", "nl3d.key.z", nullptr, nullptr, nullptr, "nl3d.key.tilde", "nl3d.key.delete",
    };
    return IDENTIFIERS[code ^ SHORTCUT_KEY_INDEX_BIAS];
}

}
