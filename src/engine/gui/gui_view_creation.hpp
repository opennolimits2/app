#pragma once

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/border_view.hpp"
#include "engine/gui/button_view.hpp"
#include "engine/gui/canvas_view.hpp"
#include "engine/gui/check_box_view.hpp"
#include "engine/gui/color_field_view.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/horizontal_line_view.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/label_view.hpp"
#include "engine/gui/progress_view.hpp"
#include "engine/gui/scroll_view.hpp"
#include "engine/gui/slider_view.hpp"
#include "engine/gui/splitter_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <string>
#include <utility>

namespace engine::gui {

struct CheckBoxView;
struct ColorFieldView;
struct ComboBoxView;
struct GridView;
struct HorizontalLineView;
struct HTMLView;
struct ListView;
struct MenuBarView;
struct ProgressView;
struct RadioButtonGroupView;
struct RadioButtonView;
struct SpinButtonView;
struct SplitterView;
struct TableView;
struct TreeView;

IntrusivePointer<ButtonView> create_button_view();
IntrusivePointer<ImageView> create_image_view(std::uint32_t const& flags);
IntrusivePointer<TextFieldView> create_text_field_view(std::uint32_t const& flags, TextFieldValueType value_type);
IntrusivePointer<ScrollView> create_scroll_view();
IntrusivePointer<SliderView> create_slider_view();
IntrusivePointer<HorizontalLineView> create_horizontal_line_view();
IntrusivePointer<BorderView> create_border_view();
IntrusivePointer<LabelView> create_label_view();
IntrusivePointer<LabelView> create_label_view_with_text(char const* text);
IntrusivePointer<LabelView> create_label_view_with_string(std::string const& text);
IntrusivePointer<View> create_plain_view();
IntrusivePointer<engine::Bitmap> load_gui_bitmap(JobState& job, FilePath const& path, bool fix_alpha);
IntrusivePointer<engine::Bitmap> scale_gui_bitmap(engine::Bitmap const* source, Size const* size);

inline IntrusivePointer<engine::Bitmap> bitmap_reference(IntrusivePointer<RefObject> reference) {
    return IntrusivePointer<engine::Bitmap>(static_cast<engine::Bitmap*>(reference.release_ownership()));
}

IntrusivePointer<CheckBoxView> create_check_box_view();
IntrusivePointer<ProgressView> create_progress_view(bool option);
IntrusivePointer<HorizontalLineView> create_horizontal_line_view();
IntrusivePointer<ColorFieldView> create_color_field_view();
IntrusivePointer<CanvasView> create_canvas_view();
IntrusivePointer<SplitterView> create_splitter_view();

}
