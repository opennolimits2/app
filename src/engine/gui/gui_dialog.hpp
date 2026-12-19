#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/ref_object.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <string>

namespace engine {
struct JobState;
}

namespace engine::gui {
struct Dialog;
struct DataExchange;
struct GUIObject;

enum class DialogResult {
    cancelled = 1,
    accepted,
    answered_yes,
    answered_no,
    application_ended,
};

using PressHandlers = std::map<std::string, std::function<void()>>;

struct Dialog : Window {
    Dialog();
    ~Dialog() override;

    void show() override;
    void hide() override;
    using GUIObject::handle_object_event;
    virtual bool handle_object_event(GUIObject* source, ObjectEventData const* data);
    virtual bool handle_pressed(GUIObject* source);
    virtual void help_requested();
    virtual bool handle_action(View* view);
    virtual bool handle_window_event(Window* source, WindowEvent type, std::int32_t argument, Variant const* first, Variant const* second);
    virtual bool accepts_close_request(bool forced);
    virtual void update(std::int32_t time);
    virtual bool key_event(std::int32_t key, std::int32_t modifiers, std::int32_t action);
    virtual void exchange_data(DataExchange* exchange);
    virtual void update_controls();
    virtual bool confirm_close(DialogResult reason);
    virtual void focus_initial_view();

    IntrusivePointer<RefObject> object_event_callback;
    IntrusivePointer<RefObject> window_event_callback;
    DialogResult result{};
    bool exchanging_data = false;
    PressHandlers press_handlers;

    bool load(JobState& job, FilePath const& path, bool modal);
    void load_path(FilePath const& path, bool modal);
    void request_close(DialogResult reason);
    bool transfer_data(bool from_controls, char const* view_name);
    DialogResult run_modal();
    bool object_event(GUIObject* source, ObjectEventData const* data);
    bool window_event(Window* source, WindowEvent type, std::int32_t argument, Variant const* first, Variant const* second);
    static void add_press_handler(PressHandlers& handlers, char const* name, std::function<void()> handler);
};
}
