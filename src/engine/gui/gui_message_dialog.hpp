#pragma once

#include "engine/gui/button_view.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/label_view.hpp"
#include "engine/gui/message_dialog_flag.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::gui {
struct MessageDialog : Dialog {
    MessageDialog(char const* title, char const* text, MessageDialogFlag requested_buttons);

    using Dialog::handle_object_event;
    bool handle_object_event(GUIObject* source, ObjectEventData const* data) override;
    bool handle_window_event(Window* source, WindowEvent type, std::int32_t argument, Variant const* first, Variant const* second) override;
    virtual void accepted();
    virtual void cancelled();
    virtual void answered_yes();
    virtual void answered_no();

    IntrusivePointer<ButtonView> first_button;
    IntrusivePointer<ButtonView> second_button;
    IntrusivePointer<ButtonView> third_button;
    IntrusivePointer<ImageView> icon_view;
    std::vector<IntrusivePointer<LabelView>> text_labels;
    MessageDialogFlag buttons{};
    std::int32_t icon_size = 0;

    void layout_text(char const* text);
    void layout_buttons(std::int32_t width, std::int32_t height);
    void remove_from_content(View& child);
    void add_to_content(View& child);
    void add_button(IntrusivePointer<ButtonView>& slot, IntrusivePointer<ButtonView> created, char const* identifier, bool is_default);
    static DialogResult show_modal(char const* title, char const* text, MessageDialogFlag const* buttons);
};

bool open_url(char const* url);
}
