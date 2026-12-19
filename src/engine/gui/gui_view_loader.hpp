#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_window_loader.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstdint>

namespace engine {

struct JobState;
struct XMLTagElement;

}

namespace engine::gui {

struct View;
struct BorderView;
struct CheckBoxView;
struct ImageView;
struct LabelView;
struct ListView;
struct ScrollView;
struct SliderView;
struct SpinButtonView;
struct SplitterView;
struct TabView;
struct TextFieldView;
struct TreeView;
struct GridView;

bool load_view_properties(JobState& job, FilePath const& path, XMLTagElement* element, View* view, RefObject* object_callback);
bool load_image_view_attributes(JobState& job, FilePath const& path, XMLTagElement* element, ImageView* view);
bool load_splitter_view_attributes(JobState& job, FilePath const& path, XMLTagElement* element, SplitterView* view);
bool load_border_view_attributes(JobState& job, FilePath const& path, XMLTagElement* element, BorderView* view);
bool load_text_field_view_attributes(JobState& job, FilePath const& path, XMLTagElement* element, TextFieldView* view);

bool load_label_view_attributes(JobState& job, FilePath const& path, XMLTagElement* element, LabelView* view);
bool load_slider_view_attributes(JobState& job, FilePath const& path, XMLTagElement* element, SliderView* view);
bool load_list_view_attributes(JobState& job, FilePath const& path, XMLTagElement* element, ListView* view);
bool load_tree_view_attributes(JobState& job, FilePath const& path, XMLTagElement* element, TreeView* view);

char const* shortcut_key_identifier(std::uint8_t code);

template <typename Derived>
IntrusivePointer<View>& assign_view_reference(IntrusivePointer<View>& target, IntrusivePointer<Derived> const& source);

}
