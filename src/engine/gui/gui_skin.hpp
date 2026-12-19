#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/skin_condition.hpp"
#include "engine/gui/skin_font.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct Bitmap;
struct File;
struct JobState;
struct XMLTagElement;
}

namespace engine::gui {
struct Font;
struct GUIObject;
struct Graphics;
struct GuiParameters;
struct Skin;
struct SkinClass;
struct SkinClassEntry;
struct SkinStyleEntry;

enum class SkinPropertyType {
    boolean,
    integer,
    text,
    color,
    font,
    image,
    insets,
    size,
    point,
    rect,
};

struct SkinProperty {
    std::string name;
    std::string value;
    SkinPropertyType type = SkinPropertyType::boolean;

    bool operator==(SkinProperty const& other) const;
};

struct SkinStyle {
    Skin* skin = nullptr;
    std::string name;
    std::vector<SkinProperty> properties;
    bool repaints_on_hover = false;
    std::unique_ptr<std::vector<std::int32_t>> program;

    void draw(Graphics* graphics, Skin* skin, GUIObject* object) const;
    SkinProperty const* find_property(char const* property_name) const;
    std::string const* find_text(char const* property_name) const;
    bool find_boolean(char const* property_name, bool* result) const;
    bool find_integer(char const* property_name, std::int32_t* result, bool scale) const;
    bool find_color(char const* property_name, std::uint32_t* result) const;
    bool find_insets(char const* property_name, Insets* result, bool scale) const;
    bool find_size(char const* property_name, Size* result, bool scale) const;
    bool find_point(char const* property_name, Point* result, bool scale) const;
    bool find_rect(char const* property_name, Rect* result, bool scale) const;
    IntrusivePointer<Font> find_font(char const* property_name) const;
    IntrusivePointer<Bitmap> find_image(char const* property_name) const;
    SkinProperty const* find_typed_property(char const* property_name, SkinPropertyType type) const;

private:
    static std::int32_t factor_for(bool integer_scaled, std::int32_t factor);
    static void scale_clamped(std::int32_t& value, bool integer_scaled, std::int32_t factor);
    static bool parse_skin_integers(std::string const& text, std::int32_t count, std::int32_t* values, bool* integer_scaled);
    static bool is_sign(char character);
};

struct SkinClass {
    Skin* skin = nullptr;
    std::string name;
    std::vector<std::unique_ptr<SkinStyle>> styles;

    SkinStyle* find_style(char const* style_name) const;
};

struct SkinNamedColor {
    std::string name;
    std::uint32_t color = 0;

    bool operator==(SkinNamedColor const& other) const = default;
};

struct SkinNamedBitmap {
    std::string name;
    IntrusivePointer<RefObject> bitmap;
};

struct SkinData {
    std::string name;
    std::vector<std::unique_ptr<SkinClass>> classes;
    std::vector<SkinNamedBitmap> named_bitmaps;
    std::vector<std::string> strings;
    std::vector<SkinNamedColor> named_colors;
    std::vector<SkinFont> fonts;

    std::string const* string_at(std::int32_t index) const;
    bool find_color(char const* color_name, std::uint32_t* color) const;
    bool resolve_color(std::string const& text, std::uint32_t* color) const;
    std::size_t string_index(std::string const& text);
    void set_bitmap(std::string const& bitmap_name, IntrusivePointer<RefObject> bitmap);
    void set_color(std::string const& color_name, std::uint32_t color);
    void set_font(std::string const& font_name, FilePath const& file, std::int32_t pixel_size, bool antialiasing, bool no_lcd_smooth);
    bool load(JobState& job, GuiParameters const& parameters, Skin* skin, std::string const& variant);
    void parse_color(JobState& job, XMLTagElement* element, std::string* error);
    void parse_image(JobState& job, XMLTagElement* element, std::string* error, FilePath const* directory);
    void parse_font(JobState& job, XMLTagElement* element, std::string* error, FilePath const* directory);
    void parse_class(JobState& job, XMLTagElement* element, std::string* error, Skin* skin);
    std::string parse_styles(XMLTagElement* element, SkinClass* skin_class, Skin* skin);
    std::string parse_style(XMLTagElement* element, SkinStyle* style, std::int32_t sub_block, Skin* skin);
    void read_color(XMLTagElement const* element, std::string& error, std::string& id, std::string& value);
    void read_image(JobState& job, XMLTagElement const* element, std::string& error, FilePath const& directory, std::string& id, std::string& file);
    void read_font(XMLTagElement const* element, std::string& error, FilePath const& directory, std::string& id, std::string& file, std::string& extension,
                   FilePath& font_path, FilePath& full_path);
    void read_document(JobState& job, File* file, std::string& error, FilePath const& directory, Skin* skin, std::string const& variant);

private:
    void load_image(JobState& job, XMLTagElement const* element, std::string& error, FilePath const& directory, std::string const& id, std::string const& file,
                    std::int32_t& logical_width, std::int32_t& logical_height);
    void read_elements(JobState& job, XMLTagElement const* root, std::string& error, FilePath const& directory, Skin* skin, std::string const& variant,
                       std::string& text);
};

struct Skin {
    std::unique_ptr<SkinData> data;

    Skin();
    ~Skin();
    bool load(JobState& job, GuiParameters const& parameters, std::string const& variant);
    void reset();

    SkinData* skin_data() const;
    SkinClass* find_class(char const* class_name) const;
    RefObject* find_bitmap(char const* bitmap_name) const;
    IntrusivePointer<Bitmap> bitmap(char const* bitmap_name) const;
    bool find_font(char const* font_name, FilePath* file, std::int32_t* pixel_size, bool* antialiasing, bool* no_lcd_smooth) const;
    bool find_color(char const* color_name, std::uint32_t* color) const;
};

enum class SkinAnchor {
    none,
    width,
    height,
    half_width,
    half_height,
    bitmap_width,
    bitmap_height,
};

enum class SkinScaling {
    scaled,
    pixels,
    logical,
};

enum class SkinOperation {
    end,
    set_color,
    set_color_property,
    draw_line,
    draw_line_ex,
    draw_rect,
    fill_rect,
    draw_element,
    print_text,
    print_property_text,
    text_out,
    set_font,
    branch,
    clip,
    end_clip,
    set_image,
    draw_image,
    draw_circle,
    set_draw_mode,
    set_fill_style,
    draw_rect_rounded,
    fill_rect_rounded,
    set_gradient_color,
    gradient_rect,
    fill_triangle_i,
    fill_triangle_r,
    fill_quad_r,
    set_saturation,
};

bool parse_color_code(std::string const& text, std::uint32_t* color);
std::string parse_skin_condition(char const* text, std::vector<SkinCondition>* conditions);
bool find_skin_color(Skin const* skin, char const* color_name, std::uint32_t* color);
IntrusivePointer<Font> skin_font(Skin const* skin, char const* font_name, bool overrides_size, std::int32_t pixel_size);
bool is_dark_skin();
}
