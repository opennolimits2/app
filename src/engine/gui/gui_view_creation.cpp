#include "engine/gui/gui_view_creation.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/material_shader.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

namespace engine::gui {

IntrusivePointer<ImageView> create_image_view(std::uint32_t const& flags) {
    return IntrusivePointer<ImageView>{new ImageView(flags)};
}

IntrusivePointer<LabelView> create_label_view() {
    return IntrusivePointer<LabelView>{new LabelView()};
}

IntrusivePointer<LabelView> create_label_view_with_text(char const* text) {
    return IntrusivePointer<LabelView>{new LabelView(text)};
}

IntrusivePointer<LabelView> create_label_view_with_string(std::string const& text) {
    return IntrusivePointer<LabelView>{new LabelView(text)};
}

IntrusivePointer<ButtonView> create_button_view() {
    return IntrusivePointer<ButtonView>{new ButtonView()};
}

IntrusivePointer<BorderView> create_border_view() {
    return IntrusivePointer<BorderView>{new BorderView()};
}

IntrusivePointer<HorizontalLineView> create_horizontal_line_view() {
    return IntrusivePointer<HorizontalLineView>{new HorizontalLineView()};
}

IntrusivePointer<ColorFieldView> create_color_field_view() {
    return IntrusivePointer<ColorFieldView>{new ColorFieldView()};
}

IntrusivePointer<SplitterView> create_splitter_view() {
    return IntrusivePointer<SplitterView>{new SplitterView()};
}

IntrusivePointer<ScrollView> create_scroll_view() {
    return IntrusivePointer<ScrollView>{new ScrollView()};
}

IntrusivePointer<TextFieldView> create_text_field_view(std::uint32_t const& flags, TextFieldValueType value_type) {
    return IntrusivePointer<TextFieldView>{new TextFieldView(flags, value_type)};
}

IntrusivePointer<engine::Bitmap> load_gui_bitmap(JobState& job, FilePath const& path, bool fix_alpha) {
    auto bitmap = load_bitmap(job, path);
    if (bitmap.get() != nullptr && fix_alpha) {
        bitmap->fix_zero_alpha(false, false);
    }
    return bitmap;
}

IntrusivePointer<engine::Bitmap> scale_gui_bitmap(engine::Bitmap const* source, Size const* size) {
    IntrusivePointer<engine::Bitmap> result;
    if (source == nullptr || size->width < 1 || size->height < 1) {
        return result;
    }
    result = create_bitmap();
    engine::BitmapSize const target = {.width = size->width, .height = size->height};
    result->set_size(target);
    source->scale_into(target, true, true, result->pixels.get());
    return result;
}

IntrusivePointer<View> create_plain_view() {
    return IntrusivePointer<View>{new View()};
}

}
