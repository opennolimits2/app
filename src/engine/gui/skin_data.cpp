#include "engine/gui/gui_skin.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/csv_helper.hpp"
#include "engine/engine_option.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_parameters.hpp"
#include "engine/gui/skin_condition.hpp"
#include "engine/gui/skin_coordinate.hpp"
#include "engine/gui/skin_font.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/material_shader.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace engine::gui {
std::size_t SkinData::string_index(std::string const& text) {
    auto const count = strings.size();
    for (std::size_t index = 0; index < count; ++index) {
        if (strings[index] == text) {
            return index;
        }
    }
    strings.push_back(text);
    ASSERT(count < INT32_MAX);
    return count;
}

void SkinData::set_bitmap(std::string const& bitmap_name, IntrusivePointer<RefObject> bitmap) {
    auto* entry = static_cast<SkinNamedBitmap*>(nullptr);
    for (auto& candidate : named_bitmaps) {
        if (candidate.name == bitmap_name) {
            entry = &candidate;
            break;
        }
    }
    if (entry == nullptr) {
        entry = &named_bitmaps.emplace_back();
        entry->name = bitmap_name;
    }
    std::swap(entry->bitmap, bitmap);
}

void SkinData::set_color(std::string const& color_name, std::uint32_t color) {
    for (auto& entry : named_colors) {
        if (entry.name == color_name) {
            entry.color = color;
            return;
        }
    }
    named_colors.emplace_back(color_name, color);
}

void SkinData::set_font(std::string const& font_name, FilePath const& file, std::int32_t pixel_size, bool antialiasing, bool no_lcd_smooth) {
    for (auto& entry : fonts) {
        if (entry.name == font_name) {
            entry.file.assign(file);
            entry.pixel_size = pixel_size;
            entry.antialiasing = antialiasing;
            entry.no_lcd_smooth = no_lcd_smooth;
            return;
        }
    }
    auto& entry = fonts.emplace_back();
    entry.name = font_name;
    entry.file.assign(file);
    entry.pixel_size = pixel_size;
    entry.antialiasing = antialiasing;
    entry.no_lcd_smooth = no_lcd_smooth;
}

bool SkinData::find_color(char const* color_name, std::uint32_t* color) const {
    for (auto const& named_color : named_colors) {
        if (named_color.name == color_name) {
            *color = named_color.color;
            return true;
        }
    }
    return false;
}

bool SkinData::resolve_color(std::string const& text, std::uint32_t* color) const {
    if (!text.empty() && text[0] == '#') {
        return parse_color_code(text, color);
    }
    return find_color(text.c_str(), color);
}

namespace {
constexpr std::int32_t FULL_SATURATION = 0xff;

constexpr char PATH_SEPARATOR = '/';

constexpr std::int32_t MISSING_PROTOCOL = -1;

void apply_logical_size(engine::Bitmap& bitmap, std::int32_t& logical_width, std::int32_t& logical_height) {
    auto height = bitmap.size.height;
    auto width = bitmap.size.width;
    if (logical_width >= 1) {
        scale_value(logical_width, logical_width);
        width = logical_width;
    }
    if (logical_height >= 1) {
        scale_value(logical_height, logical_height);
        height = logical_height;
    }
    if (width == bitmap.size.width && height == bitmap.size.height) {
        return;
    }
    engine::BitmapSize const size = {.width = width, .height = height};
    bitmap.resize(size, true, true);
}

constexpr std::int32_t INSIDE_SUB_BLOCK = 1;

constexpr std::int32_t UNKNOWN_ALIGNMENT = -1;

struct NamedValue {
    char const* name;
    std::int32_t value;
};

struct NamedPropertyType {
    char const* name;
    SkinPropertyType type;
};

struct ShapeTag {
    char const* name;
    SkinOperation operation;
    std::span<char const* const> attributes;
};

constexpr std::array PROPERTY_TYPES = {
    NamedPropertyType{.name = "bool", .type = SkinPropertyType::boolean},  NamedPropertyType{.name = "int", .type = SkinPropertyType::integer},
    NamedPropertyType{.name = "string", .type = SkinPropertyType::text},   NamedPropertyType{.name = "color", .type = SkinPropertyType::color},
    NamedPropertyType{.name = "fontid", .type = SkinPropertyType::font},   NamedPropertyType{.name = "imageid", .type = SkinPropertyType::image},
    NamedPropertyType{.name = "insets", .type = SkinPropertyType::insets}, NamedPropertyType{.name = "size", .type = SkinPropertyType::size},
    NamedPropertyType{.name = "point", .type = SkinPropertyType::point},   NamedPropertyType{.name = "rect", .type = SkinPropertyType::rect},
};

constexpr std::array DRAW_MODES = {
    NamedValue{.name = "replace", .value = static_cast<std::int32_t>(BlendMode::copy)},
    NamedValue{.name = "alphablend", .value = static_cast<std::int32_t>(BlendMode::alpha_blend)},
    NamedValue{.name = "mulcolor", .value = static_cast<std::int32_t>(BlendMode::modulate)},
    NamedValue{.name = "bitmapmulcoloralphablend", .value = static_cast<std::int32_t>(BlendMode::modulate_alpha_blend)},
    NamedValue{.name = "bitmapinvmulcoloralphablend", .value = static_cast<std::int32_t>(BlendMode::inverted_modulate_alpha_blend)},
};

constexpr std::array FILL_STYLES = {
    NamedValue{.name = "solid", .value = 0},
    NamedValue{.name = "gradient", .value = 1},
};

constexpr std::array GRADIENT_COLORS = {
    NamedValue{.name = "gradient1color", .value = static_cast<std::int32_t>(GradientCorner::top_left)},
    NamedValue{.name = "gradient2color", .value = static_cast<std::int32_t>(GradientCorner::top_right)},
    NamedValue{.name = "gradient3color", .value = static_cast<std::int32_t>(GradientCorner::bottom_right)},
    NamedValue{.name = "gradient4color", .value = static_cast<std::int32_t>(GradientCorner::bottom_left)},
};

constexpr std::array HORIZONTAL_ALIGNMENTS = {
    NamedValue{.name = "left", .value = static_cast<std::int32_t>(LabelAlignment::start)},
    NamedValue{.name = "right", .value = static_cast<std::int32_t>(LabelAlignment::end)},
    NamedValue{.name = "center", .value = static_cast<std::int32_t>(LabelAlignment::fill)},
};

constexpr std::array VERTICAL_ALIGNMENTS = {
    NamedValue{.name = "top", .value = static_cast<std::int32_t>(LabelAlignment::start)},
    NamedValue{.name = "bottom", .value = static_cast<std::int32_t>(LabelAlignment::end)},
    NamedValue{.name = "middle", .value = static_cast<std::int32_t>(LabelAlignment::fill)},
};

constexpr std::array<char const*, 3> CIRCLE_ATTRIBUTES = {"x", "y", "r"};

constexpr std::array<char const*, 4> RECTANGLE_ATTRIBUTES = {"x1", "y1", "x2", "y2"};

constexpr std::array<char const*, 5> ROUNDED_RECTANGLE_ATTRIBUTES = {"x1", "y1", "x2", "y2", "r"};

constexpr std::array<char const*, 6> TRIANGLE_ATTRIBUTES = {"x1", "y1", "x2", "y2", "x3", "y3"};

constexpr std::array<char const*, 8> QUAD_ATTRIBUTES = {"x1", "y1", "x2", "y2", "x3", "y3", "x4", "y4"};

constexpr std::array<char const*, 4> IMAGE_PLACEMENT_ATTRIBUTES = {"dx", "dy", "sw", "sh"};

constexpr std::array<char const*, 4> IMAGE_SOURCE_ATTRIBUTES = {"sx", "sy", "dw", "dh"};

constexpr std::array SHAPE_TAGS = {
    ShapeTag{.name = "drawline", .operation = SkinOperation::draw_line, .attributes = RECTANGLE_ATTRIBUTES},
    ShapeTag{.name = "drawlineex", .operation = SkinOperation::draw_line_ex, .attributes = RECTANGLE_ATTRIBUTES},
    ShapeTag{.name = "drawrect", .operation = SkinOperation::draw_rect, .attributes = RECTANGLE_ATTRIBUTES},
    ShapeTag{.name = "drawrectrounded", .operation = SkinOperation::draw_rect_rounded, .attributes = ROUNDED_RECTANGLE_ATTRIBUTES},
    ShapeTag{.name = "fillrectrounded", .operation = SkinOperation::fill_rect_rounded, .attributes = ROUNDED_RECTANGLE_ATTRIBUTES},
    ShapeTag{.name = "fillrect", .operation = SkinOperation::fill_rect, .attributes = RECTANGLE_ATTRIBUTES},
    ShapeTag{.name = "gradientrect", .operation = SkinOperation::gradient_rect, .attributes = RECTANGLE_ATTRIBUTES},
    ShapeTag{.name = "filltriangle_i", .operation = SkinOperation::fill_triangle_i, .attributes = TRIANGLE_ATTRIBUTES},
    ShapeTag{.name = "filltriangle_r", .operation = SkinOperation::fill_triangle_r, .attributes = TRIANGLE_ATTRIBUTES},
    ShapeTag{.name = "fillquad_r", .operation = SkinOperation::fill_quad_r, .attributes = QUAD_ATTRIBUTES},
};

struct StyleParser {
    SkinData& data;
    SkinStyle* style;
    std::int32_t sub_block;
    Skin* skin;
    std::string& error;
    std::string& text;
    std::string& value;
    std::string& type;
    std::vector<std::int32_t>* program;
    std::vector<SkinCondition> conditions{};
    std::array<SkinCoordinate, 8> coordinates{};

    void emit(std::int32_t word) {
        program->push_back(word);
    }

    void emit_operation(SkinOperation operation) {
        emit(static_cast<std::int32_t>(operation));
    }

    void emit_coordinate(SkinCoordinate const& coordinate) {
        emit(static_cast<std::int32_t>(coordinate.anchor));
        emit(coordinate.value);
        emit(static_cast<std::int32_t>(coordinate.scaling));
    }

    void emit_coordinates(std::size_t count) {
        for (std::size_t index = 0; index < count; ++index) {
            emit_coordinate(coordinates[index]);
        }
    }

    void emit_string_index(SkinOperation operation) {
        auto const string_index = data.string_index(text);
        emit_operation(operation);
        emit(static_cast<std::int32_t>(string_index));
    }

    void report(char const* tag) {
        format_text(error, "Error in '%s'", tag);
    }

    bool parse_coordinate(std::size_t index) {
        auto& coordinate = coordinates[index];
        return coordinate.parse(text);
    }

    void read_required_coordinate(XMLTagElement const* child, char const* attribute, std::size_t index, char const* tag) {
        if (!error.empty()) {
            return;
        }
        if (!child->get_attribute(attribute, text)) {
            report(tag);
        }
        if (error.empty() && !parse_coordinate(index)) {
            report(tag);
        }
    }

    void read_optional_coordinate(XMLTagElement const* child, char const* attribute, std::size_t index, char const* tag) {
        if (!error.empty()) {
            return;
        }
        if (child->get_attribute(attribute, text) && !parse_coordinate(index)) {
            report(tag);
        }
    }

    bool read_required_coordinates(XMLTagElement const* child, std::span<char const* const> attributes, char const* tag) {
        for (std::size_t index = 0; index < attributes.size(); ++index) {
            read_required_coordinate(child, attributes[index], index, tag);
        }
        return error.empty();
    }

    bool read_point(XMLTagElement const* child) {
        return child->get_attribute("x", text) && parse_coordinate(0) && child->get_attribute("y", text) && parse_coordinate(1);
    }

    void parse_branch(XMLTagElement* child) {
        if (!child->get_attribute("state", text)) {
            error.assign("Error in 'if'");
            return;
        }
        error = parse_skin_condition(text.c_str(), &conditions);
        if (!error.empty()) {
            return;
        }
        if (std::ranges::any_of(conditions, [](SkinCondition const& condition) { return condition.state == static_cast<std::int32_t>(State::mouse_over); })) {
            style->repaints_on_hover = true;
        }
        emit_operation(SkinOperation::branch);
        auto const count = static_cast<std::int32_t>(conditions.size());
        emit(count);
        for (std::int32_t index = 0; index < count; ++index) {
            auto const& condition = conditions[static_cast<std::size_t>(index)];
            emit(condition.negated);
            emit(condition.state);
        }
        emit(0);
        auto const block_start = static_cast<std::int32_t>(program->size());
        error = data.parse_style(child, style, INSIDE_SUB_BLOCK, skin);
        if (!error.empty()) {
            return;
        }
        (*program)[static_cast<std::size_t>(block_start - 1)] = static_cast<std::int32_t>(program->size()) - block_start;
    }

    void parse_property(XMLTagElement const* child) {
        if (sub_block != 0) {
            error.assign("'property' tag not allowed inside sub-block");
            return;
        }
        if (!child->get_attribute("name", text) || !child->get_attribute("value", value) || !child->get_attribute("type", type)) {
            report("property");
            return;
        }
        auto const property_type =
            std::ranges::find_if(PROPERTY_TYPES, [&](NamedPropertyType const& named) { return string_equals(type, named.name); });
        if (property_type == PROPERTY_TYPES.end()) {
            report("property");
            return;
        }
        auto& property = style->properties.emplace_back();
        property.name = text;
        property.value = value;
        property.type = property_type->type;
    }

    void parse_clip(XMLTagElement* child) {
        if (!read_required_coordinates(child, RECTANGLE_ATTRIBUTES, "clip")) {
            return;
        }
        emit_operation(SkinOperation::clip);
        emit_coordinates(RECTANGLE_ATTRIBUTES.size());
        error = data.parse_style(child, style, INSIDE_SUB_BLOCK, skin);
        if (!error.empty()) {
            return;
        }
        emit_operation(SkinOperation::end_clip);
    }

    void parse_draw_element(XMLTagElement const* child) {
        if (!child->get_attribute("name", text)) {
            report("drawelem");
            return;
        }
        auto const element_index = data.string_index(text);
        if (!read_required_coordinates(child, RECTANGLE_ATTRIBUTES, "drawelem")) {
            return;
        }
        emit_operation(SkinOperation::draw_element);
        emit(static_cast<std::int32_t>(element_index));
        emit_coordinates(RECTANGLE_ATTRIBUTES.size());
    }

    void parse_shape(XMLTagElement const* child, ShapeTag const& shape) {
        if (!read_required_coordinates(child, shape.attributes, shape.name)) {
            return;
        }
        emit_operation(shape.operation);
        emit_coordinates(shape.attributes.size());
    }

    void parse_text_out(XMLTagElement const* child) {
        if (!read_point(child) || !child->get_attribute("method", text)) {
            report("textout");
            return;
        }
        auto const method = data.string_index(text);
        emit_operation(SkinOperation::text_out);
        emit_coordinates(2);
        emit(static_cast<std::int32_t>(method));
    }

    std::int32_t read_alignment(XMLTagElement const* child, char const* attribute, std::span<NamedValue const> alignments) {
        if (!child->get_attribute(attribute, text)) {
            return alignments.front().value;
        }
        for (auto const& alignment : alignments) {
            if (compare_case_insensitive_utf8(text.c_str(), alignment.name) == 0) {
                return alignment.value;
            }
        }
        report("printtext");
        return UNKNOWN_ALIGNMENT;
    }

    void parse_print_text(XMLTagElement const* child) {
        if (!read_point(child)) {
            report("printtext");
            return;
        }
        auto const horizontal = read_alignment(child, "halign", HORIZONTAL_ALIGNMENTS);
        auto const vertical = read_alignment(child, "valign", VERTICAL_ALIGNMENTS);
        if (!error.empty()) {
            return;
        }
        auto operation = SkinOperation::print_text;
        if (!child->get_attribute("string", text)) {
            if (!child->get_attribute("property", text)) {
                report("printtext");
                return;
            }
            operation = SkinOperation::print_property_text;
        }
        auto const text_index = data.string_index(text);
        emit_operation(operation);
        emit_coordinates(2);
        emit(static_cast<std::int32_t>(text_index));
        emit(horizontal);
        emit(vertical);
    }

    void emit_named_setting(SkinOperation operation, std::span<NamedValue const> names, char const* setting) {
        auto const named = std::ranges::find_if(names, [&](NamedValue const& candidate) { return string_equals(text, candidate.name); });
        if (named == names.end()) {
            report(setting);
            return;
        }
        emit_operation(operation);
        emit(named->value);
    }

    void emit_color_setting() {
        std::uint32_t color = 0;
        if (!data.resolve_color(text, &color)) {
            report("color");
            return;
        }
        emit_operation(SkinOperation::set_color);
        emit(static_cast<std::int32_t>(color));
    }

    void emit_saturation_setting() {
        emit_operation(SkinOperation::set_saturation);
        auto const saturation = to_int32(text.c_str());
        auto const limited = saturation < FULL_SATURATION ? saturation : FULL_SATURATION;
        emit(limited > 0 ? limited : 0);
    }

    void emit_gradient_color_setting(NamedValue const& gradient) {
        std::uint32_t color = 0;
        if (!data.resolve_color(text, &color)) {
            report(gradient.name);
            return;
        }
        emit_operation(SkinOperation::set_gradient_color);
        emit(gradient.value);
        emit(static_cast<std::int32_t>(color));
    }

    void parse_setting(std::string const& name) {
        if (string_equals(name, "drawmode")) {
            return emit_named_setting(SkinOperation::set_draw_mode, DRAW_MODES, "drawmode");
        }
        if (string_equals(name, "fillstyle")) {
            return emit_named_setting(SkinOperation::set_fill_style, FILL_STYLES, "fillstyle");
        }
        if (string_equals(name, "imageid")) {
            return emit_string_index(SkinOperation::set_image);
        }
        if (string_equals(name, "color")) {
            return emit_color_setting();
        }
        if (string_equals(name, "colorproperty")) {
            return emit_string_index(SkinOperation::set_color_property);
        }
        if (string_equals(name, "saturation")) {
            return emit_saturation_setting();
        }
        for (auto const& gradient : GRADIENT_COLORS) {
            if (string_equals(name, gradient.name)) {
                return emit_gradient_color_setting(gradient);
            }
        }
        if (string_equals(name, "fontid")) {
            return emit_string_index(SkinOperation::set_font);
        }
        report("set");
    }

    void parse_settings(XMLTagElement const* child) {
        auto const count = static_cast<std::int32_t>(child->attribute_count());
        for (std::int32_t index = 0; index < count; ++index) {
            if (!error.empty()) {
                return;
            }
            auto const* attribute = child->attribute(static_cast<std::size_t>(index));
            text = attribute->value;
            parse_setting(attribute->name);
        }
    }

    void parse_draw_circle(XMLTagElement const* child) {
        for (std::size_t index = 0; index < CIRCLE_ATTRIBUTES.size(); ++index) {
            if (!child->get_attribute(CIRCLE_ATTRIBUTES[index], text) || !parse_coordinate(index)) {
                report("drawcircle");
            }
        }
        if (!error.empty()) {
            return;
        }
        emit_operation(SkinOperation::draw_circle);
        emit_coordinates(CIRCLE_ATTRIBUTES.size());
    }

    bool reads_repeat(XMLTagElement const* child, char const* attribute) {
        if (!child->get_attribute(attribute, text)) {
            return false;
        }
        if (string_equals(text, "repeat")) {
            return true;
        }
        if (!string_equals(text, "scale")) {
            report("drawimage");
        }
        return false;
    }

    void parse_draw_image(XMLTagElement const* child) {
        for (std::size_t index = 0; index < IMAGE_PLACEMENT_ATTRIBUTES.size(); ++index) {
            read_required_coordinate(child, IMAGE_PLACEMENT_ATTRIBUTES[index], index, "drawimage");
        }
        auto repeat = reads_repeat(child, "scalex") ? 1 : 0;
        if (reads_repeat(child, "scaley")) {
            repeat |= 2;
        }
        if (!error.empty()) {
            return;
        }
        auto const placement = coordinates;
        coordinates[0] = {};
        coordinates[1] = {};
        for (std::size_t index = 0; index < IMAGE_SOURCE_ATTRIBUTES.size(); ++index) {
            read_optional_coordinate(child, IMAGE_SOURCE_ATTRIBUTES[index], index, "drawimage");
        }
        if (!error.empty()) {
            return;
        }
        emit_operation(SkinOperation::draw_image);
        emit(repeat);
        emit_coordinate(coordinates[0]);
        emit_coordinate(coordinates[1]);
        emit_coordinate(placement[2]);
        emit_coordinate(placement[3]);
        emit_coordinate(placement[0]);
        emit_coordinate(placement[1]);
        emit_coordinate(coordinates[2]);
        emit_coordinate(coordinates[3]);
    }

    void parse(XMLTagElement* child) {
        if (child->has_name("if")) {
            return parse_branch(child);
        }
        if (child->has_name("property")) {
            return parse_property(child);
        }
        if (child->has_name("clip")) {
            return parse_clip(child);
        }
        if (child->has_name("drawelem")) {
            return parse_draw_element(child);
        }
        for (auto const& shape : SHAPE_TAGS) {
            if (child->has_name(shape.name)) {
                return parse_shape(child, shape);
            }
        }
        if (child->has_name("textout")) {
            return parse_text_out(child);
        }
        if (child->has_name("printtext")) {
            return parse_print_text(child);
        }
        if (child->has_name("set")) {
            return parse_settings(child);
        }
        if (child->has_name("drawcircle")) {
            return parse_draw_circle(child);
        }
        if (child->has_name("drawimage")) {
            return parse_draw_image(child);
        }
        format_text(error, "Unknown tag found: '%s'", child->name.c_str());
    }
};
}

void SkinData::read_color(XMLTagElement const* element, std::string& error, std::string& id, std::string& value) {
    if (!element->get_attribute("id", id) || !element->get_attribute("value", value)) {
        format_text(error, "Error in '%s'", "color");
        return;
    }
    std::uint32_t color;
    if (!parse_color_code(value, &color)) {
        format_text(error, "Error in '%s'", "color");
        return;
    }
    set_color(id, color);
}

void SkinData::load_image(JobState& job, XMLTagElement const* element, std::string& error, FilePath const& directory, std::string const& id,
                          std::string const& file, std::int32_t& logical_width, std::int32_t& logical_height) {
    std::int32_t saturation = FULL_SATURATION;
    element->get_int32_attribute("saturation", saturation);
    saturation = saturation < FULL_SATURATION ? saturation : FULL_SATURATION;
    saturation = saturation > 0 ? saturation : 0;
    FilePath path;
    path.text = file;
    if (path.text[0] != PATH_SEPARATOR && path.protocol_separator() == MISSING_PROTOCOL) {
        path.assign(directory);
        path.append_component(file.c_str());
    }
    auto bitmap = load_bitmap(job, path);
    if (bitmap.get() == nullptr) {
        error.assign("Cannot load bitmap");
        return;
    }
    if (saturation != FULL_SATURATION) {
        bitmap->set_saturation(static_cast<float>(saturation) / 255.0f);
    }
    apply_logical_size(*bitmap.get(), logical_width, logical_height);
    set_bitmap(id, IntrusivePointer<RefObject>(bitmap.release_ownership()));
}

void SkinData::read_image(JobState& job, XMLTagElement const* element, std::string& error, FilePath const& directory, std::string& id, std::string& file) {
    if (!element->get_attribute("id", id) || !element->get_attribute("file", file) || id.empty()) {
        error.assign("Image tag error");
        return;
    }
    std::int32_t logical_width = 0;
    std::int32_t logical_height = 0;
    element->get_int32_attribute("resizeToLogicalW", logical_width);
    element->get_int32_attribute("resizeToLogicalH", logical_height);
    if (!FilePath::is_valid_text(file.c_str()) || file[0] == PATH_SEPARATOR) {
        error.assign("Image tag error");
        return;
    }
    load_image(job, element, error, directory, id, file, logical_width, logical_height);
}

void SkinData::read_font(XMLTagElement const* element, std::string& error, FilePath const& directory, std::string& id, std::string& file,
                         std::string& extension, FilePath& font_path, FilePath& full_path) {
    if (!element->get_attribute("id", id)) {
        format_text(error, "Error in '%s'", "font");
        return;
    }
    if (!element->get_attribute("file", file)) {
        format_text(error, "Error in '%s'", "font");
    }
    if (id.empty() || file.empty()) {
        format_text(error, "Error in '%s'", "font");
        return;
    }
    font_path.clear();
    if (FilePath::is_valid_text(file.c_str())) {
        font_path.assign_string(file);
    } else {
        format_text(error, "Error in '%s'", "font");
    }
    if (font_path.text.empty()) {
        return;
    }
    if (font_path.text[0] == PATH_SEPARATOR || font_path.protocol_separator() != MISSING_PROTOCOL) {
        full_path.assign(font_path);
    } else {
        full_path.assign(directory);
        full_path.append_path(font_path);
    }
    std::int32_t pixel_size = 0;
    auto antialiasing = false;
    auto no_lcd_smooth = false;
    full_path.get_extension(extension);
    to_lower(extension);
    if (extension == ".ttf") {
        if (!element->get_int32_attribute("pixelsize", pixel_size)) {
            format_text(error, "Error in '%s'", "font");
        }
        if (pixel_size <= 0) {
            format_text(error, "Error in '%s'", "font");
        } else {
            element->get_bool_attribute("antialiasing", antialiasing);
            element->get_bool_attribute("no_lcdsmooth", no_lcd_smooth);
            auto const scaled_size = static_cast<double>(pixel_size) * static_cast<double>(scale());
            auto const whole_size = static_cast<std::int32_t>(std::floor(scaled_size));
            pixel_size = scaled_size - static_cast<double>(whole_size) >= 0.72 ? whole_size + 1 : whole_size;
        }
    }
    if (!error.empty()) {
        return;
    }
    set_font(id, full_path, pixel_size, antialiasing, no_lcd_smooth);
}

void SkinData::read_elements(JobState& job, XMLTagElement const* root, std::string& error, FilePath const& directory, Skin* skin,
                             std::string const& variant, std::string& text) {
    if (!root->get_attribute("version", text)) {
        error.assign("No skin version found");
        return;
    }
    if (text != "0.5") {
        error.assign("Unsupported skin version");
        set_engine_option(EngineOption::crash_report, false);
        return;
    }
    auto elements = root->tag_elements();
    while (auto* element = elements.next()) {
        if (!error.empty()) {
            return;
        }
        auto const& element_name = element->name;
        if (element_name == "font") {
            parse_font(job, element, &error, &directory);
        } else if (element_name == "image") {
            parse_image(job, element, &error, &directory);
        } else if (element_name == "color") {
            parse_color(job, element, &error);
        } else if (element_name == "theme") {
            if (element->get_attribute("id", text) && text == variant) {
                auto children = element->tag_elements();
                while (auto* child = children.next()) {
                    if (!error.empty()) {
                        return;
                    }
                    if (child->name == "font") {
                        parse_font(job, child, &error, &directory);
                    } else if (child->name == "image") {
                        parse_image(job, child, &error, &directory);
                    } else if (child->name == "color") {
                        parse_color(job, child, &error);
                    }
                }
            }
        } else if (element_name == "element") {
            parse_class(job, element, &error, skin);
        } else {
            format_text(error, "Unknown tag found: '%s'", element_name.c_str());
        }
    }
}

void SkinData::read_document(JobState& job, File* file, std::string& error, FilePath const& directory, Skin* skin,
                             std::string const& variant) {
    XMLDocumentScope scope;
    auto error_object = scope.document.load(file);
    if (error_object != nullptr) {
        error.assign("Cannot parse XML file");
        error_object.reset();
        return;
    }
    auto const* root = scope.document.root.get();
    if (root == nullptr) {
        error.assign("Incomplete XML file");
        return;
    }
    if (root->name != "skin") {
        error.assign("No skin file detected");
        return;
    }
    std::string text;
    read_elements(job, root, error, directory, skin, variant, text);
}

void SkinData::parse_color(JobState&, XMLTagElement* element, std::string* error) {
    std::string id;
    std::string value;
    read_color(element, *error, id, value);
}

void SkinData::parse_image(JobState& job, XMLTagElement* element, std::string* error, FilePath const* directory) {
    std::string id;
    std::string file;
    read_image(job, element, *error, *directory, id, file);
}

void SkinData::parse_font(JobState&, XMLTagElement* element, std::string* error, FilePath const* directory) {
    std::string id;
    std::string file;
    std::string extension;
    FilePath font_path;
    FilePath full_path;
    read_font(element, *error, *directory, id, file, extension, font_path, full_path);
}

void SkinData::parse_class(JobState&, XMLTagElement* element, std::string* error, Skin* skin) {
    std::string name;
    if (!element->get_attribute("name", name) || name.empty()) {
        format_text(*error, "Error in '%s'", "element");
        return;
    }
    auto skin_class = std::make_unique<SkinClass>(SkinClass{.skin = skin, .name = name});
    *error = parse_styles(element, skin_class.get(), skin);
    classes.push_back(std::move(skin_class));
}

std::string SkinData::parse_styles(XMLTagElement* element, SkinClass* skin_class, Skin* skin) {
    std::string error;
    std::string name;
    auto styles = element->tag_elements();
    while (auto* child = styles.next()) {
        if (!error.empty()) {
            break;
        }
        if (child->name != "style") {
            format_text(error, "Unknown tag found: '%s'", child->name.c_str());
            continue;
        }
        if (!child->get_attribute("name", name)) {
            name.clear();
        }
        auto style = std::make_unique<SkinStyle>();
        style->skin = skin;
        style->name = name;
        style->program = std::make_unique<std::vector<std::int32_t>>();
        error = parse_style(child, style.get(), 0, skin);
        style->program->push_back(0);
        style->program->shrink_to_fit();
        skin_class->styles.push_back(std::move(style));
    }
    return error;
}

std::string SkinData::parse_style(XMLTagElement* element, SkinStyle* style, std::int32_t sub_block, Skin* skin) {
    std::string error;
    std::string text;
    std::string value;
    std::string type;
    StyleParser parser{
        .data = *this,
        .style = style,
        .sub_block = sub_block,
        .skin = skin,
        .error = error,
        .text = text,
        .value = value,
        .type = type,
        .program = style->program.get(),
    };
    auto children = element->tag_elements();
    while (auto* child = children.next()) {
        if (!error.empty()) {
            break;
        }
        parser.parse(child);
    }
    return error;
}

bool SkinData::load(JobState& job, GuiParameters const& parameters, Skin* skin, std::string const& variant) {
    std::string error;
    FilePath directory;
    auto const& path = parameters.skin_path;
    path.get_directory(directory);
    name = variant;
    auto const file = open_file(path);
    if (file == nullptr) {
        std::string text;
        path.get_text(text);
        format_text(error, "Cannot find file '%s'", text.c_str());
    } else {
        read_document(job, file.get(), error, directory, skin, variant);
    }
    if (error.empty()) {
        return true;
    }
    job.add_error(error.c_str());
    return false;
}

std::string const* SkinData::string_at(std::int32_t index) const {
    auto const count = strings.size();
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    if (count <= position) {
        return nullptr;
    }
    return &strings[position];
}
}
