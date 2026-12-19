#pragma once

#include "engine/gui/button_view.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/label_view.hpp"
#include "engine/gui/progress_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::gui {
struct GUIObject;
struct Graphics;
struct ProgressDialog;

struct ProgressDialog : Window {
    ProgressDialog(char const* title, bool cancellable_request, bool compact, bool lowered);
    ~ProgressDialog() override;

    void draw_background(Graphics* graphics) override;

    double progress = 0;
    IntrusivePointer<ProgressView> progress_view;
    IntrusivePointer<ButtonView> cancel_button;
    IntrusivePointer<LabelView> text_label;
    std::array<IntrusivePointer<LabelView>, 9> outline_labels;
    std::string text;
    std::int32_t progress_percent = 0;
    std::uint32_t last_pump_time = 0;
    bool cancel_requested = false;
    bool closing = false;
    bool cancellable = false;
    bool dirty = false;

    void request_close(bool cancelled);
    void wait_until_shown();
    void set_text(char const* new_text);
    void set_progress(double value);
    void update();
    void pump(bool forced);
    void pump_messages();
    bool window_event(Window* source, WindowEvent type, std::int32_t argument, Variant const* first, Variant const* second);
    bool object_event(GUIObject* source, ObjectEventData const* data);
    void add_to_content(View& child);
};

}
