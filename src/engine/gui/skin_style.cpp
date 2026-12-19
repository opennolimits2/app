#include "engine/gui/gui_skin.hpp"

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_font.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_rect_element_object.hpp"
#include "engine/gui/skin_coordinate.hpp"
#include "engine/gui/skin_draw_elem_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/log_function.hpp"
#include "engine/string_tools.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace engine::gui {
std::int32_t SkinStyle::factor_for(bool integer_scaled, std::int32_t factor) {
    return integer_scaled ? factor : 1;
}

void SkinStyle::scale_clamped(std::int32_t& value, bool integer_scaled, std::int32_t factor) {
    if (value < 0) {
        value = 0;
    }
    if (integer_scaled) {
        value = value * factor;
        return;
    }
    scale_value(value, value);
}

bool SkinStyle::is_sign(char character) {
    return character == '+' || character == '-';
}

SkinProperty const* SkinStyle::find_typed_property(char const* property_name, SkinPropertyType type) const {
    auto const* property = find_property(property_name);
    if (property == nullptr || property->type != type) {
        return nullptr;
    }
    return property;
}

SkinProperty const* SkinStyle::find_property(char const* property_name) const {
    for (auto const& property : properties) {
        if (property.name == property_name) {
            return &property;
        }
    }
    return nullptr;
}

std::string const* SkinStyle::find_text(char const* property_name) const {
    auto const* property = find_property(property_name);
    if (property == nullptr) {
        return nullptr;
    }
    return property->type == SkinPropertyType::text ? &property->value : nullptr;
}

bool SkinStyle::find_boolean(char const* property_name, bool* result) const {
    auto const* property = find_typed_property(property_name, SkinPropertyType::boolean);
    if (property == nullptr) {
        return false;
    }
    *result = compare_case_insensitive(property->value.c_str(), "true") == 0;
    return true;
}

bool SkinStyle::find_integer(char const* property_name, std::int32_t* result, bool scale) const {
    auto const* property = find_typed_property(property_name, SkinPropertyType::integer);
    if (property == nullptr) {
        return false;
    }
    std::int32_t value = 0;
    bool integer_scaled = false;
    if (!parse_skin_integers(property->value, 1, &value, &integer_scaled)) {
        return false;
    }
    auto const factor = integer_scale();
    if (value < 0) {
        value = 0;
    }
    if (integer_scaled) {
        value = value * factor;
    } else if (scale) {
        scale_value(value, value);
    }
    *result = value;
    return true;
}

bool SkinStyle::find_color(char const* property_name, std::uint32_t* result) const {
    auto const* property = find_typed_property(property_name, SkinPropertyType::color);
    if (property == nullptr) {
        return false;
    }
    auto const* data = skin->data.get();
    auto const& value = property->value;
    std::uint32_t color = 0;
    if (!value.empty() && value[0] == '#') {
        if (!parse_color_code(value, &color)) {
            return false;
        }
    } else if (!data->find_color(value.c_str(), &color)) {
        return false;
    }
    *result = color;
    return true;
}

bool SkinStyle::find_insets(char const* property_name, Insets* result, bool scale) const {
    auto const* property = find_typed_property(property_name, SkinPropertyType::insets);
    if (property == nullptr) {
        return false;
    }
    std::array<std::int32_t, 4> values{};
    std::array<bool, 4> integer_scaled{};
    if (!parse_skin_integers(property->value, 4, values.data(), integer_scaled.data())) {
        return false;
    }
    auto const factor = integer_scale();
    if (!scale) {
        *result = {
            .top = std::max(values[0], 0) * factor_for(integer_scaled[0], factor),
            .left = std::max(values[1], 0) * factor_for(integer_scaled[1], factor),
            .bottom = std::max(values[2], 0) * factor_for(integer_scaled[2], factor),
            .right = std::max(values[3], 0) * factor_for(integer_scaled[3], factor),
        };
        return true;
    }
    for (std::size_t index = 0; index < values.size(); ++index) {
        scale_clamped(values[index], integer_scaled[index], factor);
    }
    *result = {.top = values[0], .left = values[1], .bottom = values[2], .right = values[3]};
    return true;
}

bool SkinStyle::find_size(char const* property_name, Size* result, bool scale) const {
    auto const* property = find_typed_property(property_name, SkinPropertyType::size);
    if (property == nullptr) {
        return false;
    }
    std::array<std::int32_t, 2> values{};
    std::array<bool, 2> integer_scaled{};
    if (!parse_skin_integers(property->value, 2, values.data(), integer_scaled.data())) {
        return false;
    }
    auto const factor = integer_scale();
    if (!scale) {
        *result = {
            .width = std::max(values[0], 0) * factor_for(integer_scaled[0], factor),
            .height = std::max(values[1], 0) * factor_for(integer_scaled[1], factor),
        };
        return true;
    }
    scale_clamped(values[0], integer_scaled[0], factor);
    scale_clamped(values[1], integer_scaled[1], factor);
    *result = {.width = values[0], .height = values[1]};
    return true;
}

bool SkinStyle::find_point(char const* property_name, Point* result, bool scale) const {
    auto const* property = find_typed_property(property_name, SkinPropertyType::point);
    if (property == nullptr) {
        return false;
    }
    std::array<std::int32_t, 2> values{};
    std::array<bool, 2> integer_scaled{};
    if (!parse_skin_integers(property->value, 2, values.data(), integer_scaled.data())) {
        return false;
    }
    auto const factor = integer_scale();
    if (!scale) {
        *result = {
            .x = std::max(values[0], 0) * factor_for(integer_scaled[0], factor),
            .y = std::max(values[1], 0) * factor_for(integer_scaled[1], factor),
        };
        return true;
    }
    scale_clamped(values[0], integer_scaled[0], factor);
    scale_clamped(values[1], integer_scaled[1], factor);
    *result = {.x = values[0], .y = values[1]};
    return true;
}

bool SkinStyle::find_rect(char const* property_name, Rect* result, bool scale) const {
    auto const* property = find_typed_property(property_name, SkinPropertyType::rect);
    if (property == nullptr) {
        return false;
    }
    std::array<std::int32_t, 4> values{};
    std::array<bool, 4> integer_scaled{};
    if (!parse_skin_integers(property->value, 4, values.data(), integer_scaled.data())) {
        return false;
    }
    auto const factor = integer_scale();
    values[2] = std::max(values[2], 0);
    values[3] = std::max(values[3], 0);
    if (!scale) {
        if (integer_scaled[0]) {
            values[0] = values[0] * factor;
        }
        if (integer_scaled[1]) {
            values[1] = values[1] * factor;
        }
        *result = {
            .x = values[0],
            .y = values[1],
            .width = values[2] * factor_for(integer_scaled[2], factor),
            .height = values[3] * factor_for(integer_scaled[3], factor),
        };
        return true;
    }
    for (std::size_t index = 0; index < values.size(); ++index) {
        if (integer_scaled[index]) {
            values[index] = values[index] * factor;
        } else {
            scale_value(values[index], values[index]);
        }
    }
    *result = {.x = values[0], .y = values[1], .width = values[2], .height = values[3]};
    return true;
}

IntrusivePointer<Font> SkinStyle::find_font(char const* property_name) const {
    auto const* property = find_typed_property(property_name, SkinPropertyType::font);
    if (property == nullptr) {
        return {};
    }
    return skin_font(skin, property->value.c_str(), false, 0);
}

IntrusivePointer<Bitmap> SkinStyle::find_image(char const* property_name) const {
    auto const* property = find_typed_property(property_name, SkinPropertyType::image);
    if (property == nullptr) {
        return {};
    }
    return skin->bitmap(property->value.c_str());
}

bool SkinStyle::parse_skin_integers(std::string const& text, std::int32_t count, std::int32_t* values, bool* integer_scaled) {
    if (count < 1) {
        return false;
    }
    auto const minimum_size = static_cast<std::int32_t>(static_cast<std::uint32_t>(count) * 2u - 1u);
    if (text.size() < static_cast<std::size_t>(static_cast<std::int64_t>(minimum_size))) {
        return false;
    }
    std::array<char, 13> digits{};
    std::int32_t index = 0;
    std::int32_t token_start = 0;
    std::int32_t token_length = 0;
    std::int32_t token_count = 0;
    auto in_token = false;
    while (true) {
        auto const* characters = text.data();
        auto const character = static_cast<std::uint8_t>(characters[index]);
        if (!in_token) {
            if (character == 0) {
                break;
            }
            if (character > 0x20) {
                token_length = 1;
                token_start = index;
                in_token = true;
            }
            ++index;
            continue;
        }
        if (character > 0x20) {
            ++token_length;
            ++index;
            continue;
        }
        auto length = token_length;
        auto scaled = false;
        if (token_length > 1) {
            auto const* token_end = characters + (static_cast<std::int64_t>(token_length) + static_cast<std::int64_t>(token_start));
            if ((static_cast<std::uint8_t>(token_end[-2]) & 0xdf) == 'L' && (static_cast<std::uint8_t>(token_end[-1]) & 0xdf) == 'S') {
                length = token_length - 2;
                scaled = true;
            }
        }
        auto const copied = length < 12 ? length : 12;
        auto const* token = characters + token_start;
        for (std::int32_t position = 0; position < copied; ++position) {
            auto const digit = token[position];
            if (!is_sign(digit) && !(digit >= '0' && digit <= '9')) {
                return false;
            }
            if (is_sign(digit) && position != 0) {
                return false;
            }
            digits[static_cast<std::size_t>(position)] = digit;
        }
        digits[static_cast<std::size_t>(copied)] = 0;
        if (token_count < count) {
            values[token_count] = std::atoi(digits.data());
            integer_scaled[token_count] = scaled;
        }
        ++token_count;
        if (character == 0) {
            break;
        }
        token_length = 0;
        in_token = false;
        ++index;
    }
    return token_count == count;
}

namespace {
constexpr float HALF = 0.5f;

constexpr std::int32_t TRIANGLE_CORNERS = 3;

constexpr std::int32_t QUAD_CORNERS = 4;

struct SkinProgramRun {
    Graphics* graphics;
    Skin* skin;
    GUIObject* object;
    std::int32_t const* position;
    std::int32_t width;
    std::int32_t height;
    float real_width = static_cast<float>(width);
    float real_height = static_cast<float>(height);
    float real_half_height = real_height * HALF;
    float real_half_width = real_width * HALF;
    IntrusivePointer<Bitmap> image{};
    IntrusivePointer<SkinDrawElemObject> element;

    bool traces() const {
        return graphics->traces_drawing;
    }

    void trace(char const* text) const {
        if (traces()) {
            log_leveled(LogLevel::system, "%s", text);
        }
    }

    SkinCoordinate coordinate(std::size_t word) const {
        return {.anchor = static_cast<SkinAnchor>(position[word]), .value = position[word + 1], .scaling = static_cast<SkinScaling>(position[word + 2])};
    }

    std::int32_t resolved(std::size_t word) const {
        return coordinate(word).resolve(width, height);
    }

    std::int32_t resolved_in_image(std::size_t word) const {
        return coordinate(word).resolve_in_image(width, height, image.get());
    }

    float resolved_real(std::size_t word) const {
        return coordinate(word).resolve_real(real_width, real_height, real_half_width, real_half_height);
    }

    Point resolved_point(std::size_t word) const {
        return {.x = resolved(word), .y = resolved(word + 3)};
    }

    std::string const* string_at(std::size_t word) const {
        return skin->data->string_at(position[word]);
    }

    std::size_t read_rect(std::size_t word, Rect* rect) const {
        rect->x = resolved(word);
        rect->y = resolved(word + 3);
        auto const right = resolved(word + 6);
        auto const bottom = resolved(word + 9);
        rect->width = right - rect->x;
        rect->height = bottom - rect->y;
        return word + 12;
    }

    void advance_past(std::size_t word) {
        position += word;
    }

    void set_color() {
        trace("Set Color RGBA");
        graphics->set_color(static_cast<std::uint32_t>(position[1]));
        position += 2;
    }

    void set_color_property() {
        auto const* property_name = string_at(1);
        if (property_name == nullptr) {
            log_leveled(LogLevel::warning, "%s\n", "Internal Error: unknown setcolor property detected.");
            graphics->set_color(0xff000000u);
            position += 2;
            return;
        }
        if (traces()) {
            log_system("Set Color Property '%s'", property_name->c_str());
        }
        graphics->set_color(object->color_property(property_name->c_str()));
        position += 2;
    }

    void draw_line() {
        trace("Draw Line");
        Rect rect;
        advance_past(read_rect(1, &rect));
        graphics->draw_thick_line(rect.x, rect.y, rect.width + rect.x, rect.height + rect.y, integer_scale());
    }

    void draw_line_ex() {
        trace("Draw Line Ex");
        auto const first_x = resolved_real(1);
        auto const first_y = resolved_real(4);
        auto const second_x = resolved_real(7);
        auto const second_y = resolved_real(10);
        graphics->draw_antialiased_line(first_x, first_y, second_x, second_y);
        position += 13;
    }

    void draw_rect() {
        trace("Draw Rect");
        Rect rect;
        advance_past(read_rect(1, &rect));
        graphics->draw_thick_rect(&rect, integer_scale());
    }

    void fill_rect() {
        trace("Fill Rect");
        Rect rect;
        advance_past(read_rect(1, &rect));
        graphics->fill_rect(&rect);
    }

    SkinDrawElemObject* drawing_element() {
        if (element != nullptr) {
            return element.get();
        }
        auto* created = new SkinDrawElemObject();
        created->class_name = "";
        element.reset(created);
        return created;
    }

    void draw_element() {
        trace("Draw Elem...\n\n");
        auto const* class_name = string_at(1);
        SkinStyle const* style = nullptr;
        if (class_name != nullptr) {
            auto const* skin_class = skin->find_class(class_name->c_str());
            if (skin_class != nullptr) {
                style = skin_class->find_style(object->skin_style_name.c_str());
                if (style == nullptr && !skin_class->styles.empty()) {
                    style = skin_class->styles.front().get();
                }
            }
        }
        Rect rect;
        advance_past(read_rect(2, &rect));
        if (style != nullptr) {
            auto* drawn = drawing_element();
            drawn->class_name = class_name != nullptr ? class_name->c_str() : "";
            drawn->rect = rect;
            drawn->paint(graphics);
            drawn->class_name = "";
        }
        trace("\n...Draw Elem");
    }

    void print_text() {
        auto const x = resolved(1);
        auto const y = resolved(4);
        auto const* text = string_at(7);
        if (text != nullptr) {
            graphics->print_text(x, y, static_cast<LabelAlignment>(position[8]), static_cast<LabelAlignment>(position[9]), *text);
        }
        position += 10;
    }

    void print_property_text() {
        trace("Print Text Property");
        auto const x = resolved(1);
        auto const y = resolved(4);
        auto const* property_name = string_at(7);
        if (property_name != nullptr) {
            auto const horizontal_alignment = static_cast<LabelAlignment>(position[8]);
            auto const vertical_alignment = static_cast<LabelAlignment>(position[9]);
            std::string text;
            if (object->string_property(property_name->c_str(), &text)) {
                graphics->print_text(x, y, horizontal_alignment, vertical_alignment, text);
            }
        }
        position += 10;
    }

    void text_out() {
        trace("Text Out");
        auto const x = resolved(1);
        auto const y = resolved(4);
        auto const* method = string_at(7);
        if (method != nullptr) {
            if (traces()) {
                log_system(" %s", method->c_str());
            }
            graphics->text_out(object, x, y, method->c_str());
        }
        position += 8;
    }

    void set_font() {
        trace("Set Font");
        auto const* font_name = string_at(1);
        if (font_name != nullptr) {
            auto const font = skin_font(skin, font_name->c_str(), false, 0);
            if (font.get() != nullptr) {
                graphics->set_font(font.get());
            }
        }
        position += 2;
    }

    bool holds_condition(std::int32_t negated, std::int32_t state) const {
        auto const in_state = object->is_in_state(state);
        return (negated != 0) != in_state;
    }

    void branch() {
        trace("IF");
        auto count = position[1];
        auto const* pair = position + 2;
        if (count == 0) {
            position = pair + *pair + 1;
            return;
        }
        if (count < 1) {
            position += 3;
            return;
        }
        auto holds = true;
        for (; count != 0; --count) {
            if (holds) {
                holds = holds_condition(pair[0], pair[1]);
            }
            pair += 2;
        }
        position = holds ? pair + 1 : pair + *pair + 1;
    }

    void clip() {
        trace("Push Clip");
        Rect rect;
        advance_past(read_rect(1, &rect));
        if (rect.width < 0) {
            rect.width = 0;
        }
        if (rect.height < 0) {
            rect.height = 0;
        }
        graphics->push_clip(&rect, false);
    }

    void end_clip() {
        trace("Pop Clip");
        graphics->pop_clip();
        position += 1;
    }

    void set_image() {
        trace("Set Image");
        auto const* bitmap_name = string_at(1);
        if (bitmap_name != nullptr) {
            if (traces()) {
                log_system(" %s", bitmap_name->c_str());
            }
            image = skin->bitmap(bitmap_name->c_str());
        }
        position += 2;
    }

    void draw_image() {
        auto const repeat = position[1];
        auto const source_x = resolved_in_image(2);
        auto const source_y = resolved_in_image(5);
        auto const source_width = resolved_in_image(8);
        auto const source_height = resolved_in_image(11);
        auto const x = resolved(14);
        auto const y = resolved(17);
        auto const target_width = resolved(20);
        auto const target_height = resolved(23);
        position += 26;
        auto const* bitmap = image.get();
        if (bitmap == nullptr) {
            return;
        }
        if (source_width < 1 || source_height < 1 || source_x < 0 || source_y < 0 || target_width < 1 || target_height < 1) {
            return;
        }
        if (source_width + source_x > bitmap->size.width || source_height + source_y > bitmap->size.height) {
            return;
        }
        if (target_width == source_width && target_height == source_height) {
            graphics->draw_bitmap_region(x, y, bitmap, source_x, source_y, source_width, source_height);
            return;
        }
        graphics->draw_bitmap_scaled(x, y, target_width, target_height, (repeat & 1) != 0, (repeat & 2) != 0,
                                     bitmap, source_x, source_y, source_width, source_height);
    }

    void draw_circle() {
        trace("Draw Circle");
        auto const x = resolved(1);
        auto const y = resolved(4);
        auto const radius = resolved(7);
        graphics->draw_circle(x, y, radius);
        position += 10;
    }

    void set_draw_mode() {
        auto const mode = static_cast<std::uint8_t>(position[1]);
        if (traces()) {
            log_system("Set Draw Mode %d", static_cast<std::int32_t>(mode));
        }
        graphics->set_blend_mode(static_cast<BlendMode>(mode));
        position += 2;
    }

    void set_fill_style() {
        auto const style = static_cast<std::uint8_t>(position[1]);
        if (traces()) {
            log_system("Set Fill Style %d", static_cast<std::int32_t>(style));
        }
        position += 2;
        graphics->gradient_enabled = style == 1;
    }

    void draw_rect_rounded() {
        trace("Draw Rect Rounded");
        Rect rect;
        auto const radius_word = read_rect(1, &rect);
        auto const radius = resolved(radius_word);
        auto const thickness = integer_scale();
        auto const limited = std::min(rect.width / 2, radius);
        graphics->draw_rounded_rect(&rect, std::min(rect.height / 2, limited), thickness);
        advance_past(radius_word + 3);
    }

    void fill_rect_rounded() {
        trace("Fill Rect Rounded");
        Rect rect;
        auto const radius_word = read_rect(1, &rect);
        auto const radius = resolved(radius_word);
        auto const limited = std::min(rect.height / 2, rect.width / 2);
        graphics->fill_rounded_rect(&rect, std::min(limited, radius));
        advance_past(radius_word + 3);
    }

    void set_gradient_color() {
        trace("Set Gradient Color RGBA");
        graphics->set_gradient_color(position[1], static_cast<std::uint32_t>(position[2]));
        position += 3;
    }

    void set_gradient_rect() {
        trace("Set Gradient Rect");
        Rect rect;
        advance_past(read_rect(1, &rect));
        graphics->set_gradient_rect(&rect);
    }

    void fill_triangle(SkinOperation operation) {
        std::array<Point, TRIANGLE_CORNERS> points;
        for (std::size_t corner = 0; corner < points.size(); ++corner) {
            points[corner] = resolved_point(1 + corner * 6);
        }
        graphics->fill_polygon(points.data(), TRIANGLE_CORNERS, operation == SkinOperation::fill_triangle_i);
        position += 19;
    }

    void fill_quad() {
        trace("Fill Quad R");
        std::array<Point, QUAD_CORNERS> points;
        for (std::size_t corner = 0; corner < points.size(); ++corner) {
            points[corner] = resolved_point(1 + corner * 6);
        }
        graphics->fill_polygon(points.data(), QUAD_CORNERS, false);
        position += 25;
    }

    void set_saturation() {
        trace("Set Saturation");
        graphics->set_saturation(static_cast<std::uint8_t>(position[1]));
        position += 2;
    }

    bool perform(SkinOperation operation) {
        switch (operation) {
        case SkinOperation::set_color:
            set_color();
            return true;
        case SkinOperation::set_color_property:
            set_color_property();
            return true;
        case SkinOperation::draw_line:
            draw_line();
            return true;
        case SkinOperation::draw_line_ex:
            draw_line_ex();
            return true;
        case SkinOperation::draw_rect:
            draw_rect();
            return true;
        case SkinOperation::fill_rect:
            fill_rect();
            return true;
        case SkinOperation::draw_element:
            draw_element();
            return true;
        case SkinOperation::print_text:
            print_text();
            return true;
        case SkinOperation::print_property_text:
            print_property_text();
            return true;
        case SkinOperation::text_out:
            text_out();
            return true;
        case SkinOperation::set_font:
            set_font();
            return true;
        case SkinOperation::branch:
            branch();
            return true;
        case SkinOperation::clip:
            clip();
            return true;
        case SkinOperation::end_clip:
            end_clip();
            return true;
        case SkinOperation::set_image:
            set_image();
            return true;
        case SkinOperation::draw_image:
            draw_image();
            return true;
        case SkinOperation::draw_circle:
            draw_circle();
            return true;
        case SkinOperation::set_draw_mode:
            set_draw_mode();
            return true;
        case SkinOperation::set_fill_style:
            set_fill_style();
            return true;
        case SkinOperation::draw_rect_rounded:
            draw_rect_rounded();
            return true;
        case SkinOperation::fill_rect_rounded:
            fill_rect_rounded();
            return true;
        case SkinOperation::set_gradient_color:
            set_gradient_color();
            return true;
        case SkinOperation::gradient_rect:
            set_gradient_rect();
            return true;
        case SkinOperation::fill_triangle_i:
        case SkinOperation::fill_triangle_r:
            fill_triangle(operation);
            return true;
        case SkinOperation::fill_quad_r:
            fill_quad();
            return true;
        case SkinOperation::set_saturation:
            set_saturation();
            return true;
        default:
            return false;
        }
    }

    void execute() {
        auto const saved_mode = graphics->set_blend_mode(BlendMode::copy);
        trace("Start\n");
        while (true) {
            auto const operation = static_cast<SkinOperation>(*position);
            if (traces() && operation != SkinOperation::end) {
                log_system("  OpCode %d: ", static_cast<std::int32_t>(operation));
            }
            if (!perform(operation)) {
                break;
            }
            trace("\n");
        }
        graphics->set_blend_mode(saved_mode);
        trace("End\n");
    }
};
}

void SkinStyle::draw(Graphics* graphics, Skin* skin, GUIObject* object) const {
    auto const width = object->integer_property("width");
    auto const height = object->integer_property("height");
    SkinProgramRun run{.graphics = graphics, .skin = skin, .object = object, .position = program->data(), .width = width, .height = height};
    run.execute();
}
}
