#include "engine/gui/gui_dialog.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_event_callback.hpp"
#include "engine/gui/gui_modal.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/gui_window_loader.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer.hpp"
#include "engine/terminate_program_exception.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <utility>

namespace engine::gui {
namespace {
bool is_close_button(GUIObject* source) {
    return source->has_identifier("gui.ok") || source->has_identifier("gui.okclose");
}
}

void Dialog::exchange_data(DataExchange*) {}

bool Dialog::handle_object_event(GUIObject*, ObjectEventData const*) {
    return false;
}

bool Dialog::handle_pressed(GUIObject* source) {
    auto const found = press_handlers.find(source->identifier);
    if (found == press_handlers.end()) {
        return false;
    }
    found->second();
    return true;
}

void Dialog::help_requested() {}

bool Dialog::handle_action(View*) {
    return false;
}

bool Dialog::handle_window_event(Window*, WindowEvent, std::int32_t, Variant const*, Variant const*) {
    return false;
}

bool Dialog::accepts_close_request(bool) {
    return true;
}

void Dialog::update(std::int32_t) {}

bool Dialog::key_event(std::int32_t, std::int32_t, std::int32_t) {
    return false;
}

void Dialog::update_controls() {
    transfer_data(false, nullptr);
}

bool Dialog::transfer_data(bool from_controls, char const* view_name) {
    if (exchanging_data) {
        return true;
    }
    exchanging_data = true;
    DataExchange exchange;
    exchange.window = IntrusivePointer<Window>::retained(this);
    exchange.direction = DataExchangeDirection::to_controls;
    exchange.valid = true;
    if (view_name != nullptr) {
        exchange.view_name.assign(view_name);
    }
    auto transferred = true;
    if (from_controls) {
        exchange.direction = DataExchangeDirection::validate;
        exchange_data(&exchange);
        if (!exchange.valid) {
            transferred = false;
        } else {
            exchange.direction = DataExchangeDirection::from_controls;
        }
    }
    if (transferred) {
        exchange_data(&exchange);
    }
    exchanging_data = false;
    return transferred;
}

bool Dialog::confirm_close(DialogResult reason) {
    if (reason == DialogResult::accepted && !transfer_data(true, nullptr)) {
        return false;
    }
    result = reason;
    return true;
}

void Dialog::request_close(DialogResult reason) {
    if (shown == 0 || fading_out != 0 || hide_requested) {
        return;
    }
    hide_requested = true;
    if (auto* focused = focus_view(); focused != nullptr && focused->window == this) {
        set_focus_view(nullptr, FocusReason::pointer);
    }
    if (confirm_close(reason)) {
        Window::hide();
        return;
    }
    hide_requested = false;
}

void Dialog::hide() {
    request_close(DialogResult::cancelled);
}

bool Dialog::object_event(GUIObject* source, ObjectEventData const* data) {
    if (handle_object_event(source, data)) {
        return true;
    }
    if (data->type == static_cast<std::uint8_t>(ViewEvent::action)) {
        auto* view = source->as_view();
        if (view == nullptr) {
            return false;
        }
        return handle_action(view);
    }
    if (data->type != static_cast<std::uint8_t>(ViewEvent::pressed)) {
        return false;
    }
    if (handle_pressed(source)) {
        return true;
    }
    if (is_close_button(source)) {
        request_close(DialogResult::accepted);
        return true;
    }
    if (source->has_identifier("gui.cancel")) {
        request_close(DialogResult::cancelled);
        return true;
    }
    if (source->has_identifier("gui.help")) {
        help_requested();
        return true;
    }
    return false;
}

bool Dialog::window_event(Window* source, WindowEvent type, std::int32_t argument, Variant const* first, Variant const* second) {
    auto handled = false;
    {
        auto const first_copy = *first;
        auto const second_copy = *second;
        handled = handle_window_event(source, type, argument, &first_copy, &second_copy);
    }
    if (handled) {
        return true;
    }
    if (type == WindowEvent::update) {
        update(argument);
        return true;
    }
    if (type == WindowEvent::close_requested) {
        auto const accepted = accepts_close_request(argument != 0);
        if (argument == 0 && !accepted) {
            return true;
        }
        request_close(DialogResult::cancelled);
        return true;
    }
    if (type == WindowEvent::hidden) {
        return true;
    }
    if (type == WindowEvent::key) {
        ASSERT(std::holds_alternative<std::int32_t>(*first) && std::holds_alternative<std::int32_t>(*second));
        return key_event(argument & 0xff, static_cast<std::uint8_t>(std::get<std::int32_t>(*first)), std::get<std::int32_t>(*second));
    }
    return false;
}

void Dialog::show() {
    result = DialogResult{};
    update_controls();
    Window::show();
    focus_initial_view();
}

void Dialog::focus_initial_view() {}

DialogResult Dialog::run_modal() {
    auto held_dialog = IntrusivePointer<Dialog>::retained(this);
    show();
    bring_to_front();
    auto const renders_frames = modal_loop_renders_frames();
    auto const wait = !renders_frames;
    auto application_ended = false;
    DialogResult answered{};
    do {
        application_ended = engine::process_messages(wait) || application_ended;
        answered = result;
        if (renders_frames) {
            engine::Renderer::trigger_pending_frame();
        }
    } while (answered == DialogResult{} && !application_ended);
    if (application_ended) {
        Window::hide();
        send_close_event();
        held_dialog.reset();
        renderer_post_close_request();
        return DialogResult::application_ended;
    }
    while (requests_repaint != 0) {
        engine::process_messages(wait);
        if (renders_frames) {
            engine::Renderer::trigger_pending_frame();
        }
    }
    return answered;
}

namespace {
constexpr WindowStyle initial_dialog_style{};
}

Dialog::~Dialog() {
    Window::set_event_callback_object(nullptr);
    GUIObject::set_event_callback_object(nullptr);
}

Dialog::Dialog() : Window(&initial_dialog_style) {
    result = DialogResult{};
    exchanging_data = false;
    object_event_callback.reset(new ObjectEventCallbackMemberImpl<Dialog>(this, &Dialog::object_event));
    window_event_callback.reset(new WindowEventCallbackImpl<Dialog>(this, &Dialog::window_event));
    auto* const window_callback = window_event_callback.get();
    set_event_callback(&window_callback);
}

bool Dialog::load(JobState& job, FilePath const& path, bool modal) {
    auto const loaded = Window::load(job, path, object_event_callback.get(), window_event_callback.get());
    if (loaded) {
        set_modal(modal);
        if (modal) {
            set_centered(true);
        }
    }
    return loaded;
}

void Dialog::load_path(FilePath const& path, bool modal) {
    JobState job;
    if (load(job, path, modal)) {
        return;
    }
    std::string message = "Cannot load dialog file: ";
    message.append(path.text.data(), path.text.size());
    throw TerminateProgramException(message);
}

void Dialog::add_press_handler(PressHandlers& handlers, char const* name, std::function<void()> handler) {
    auto& entry = handlers[name];
    if (entry) {
        log_error("Action for %s already added\n", name);
        return;
    }
    entry = std::move(handler);
}
}
