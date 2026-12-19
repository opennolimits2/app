#include "engine/gui/gui_progress_dialog.hpp"

#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_button_view.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_event_callback.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_modal.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/renderer.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <utility>

namespace engine::gui {

namespace {



constexpr auto regular_window_style = WindowStyle::titled | WindowStyle::movable | WindowStyle::centered | WindowStyle::modal;
constexpr auto compact_window_style = WindowStyle::custom_background | WindowStyle::without_shadow | WindowStyle::modal | WindowStyle::movable;

constexpr std::int32_t COMPACT_BAR_MINIMUM = 3;
constexpr std::int32_t SMALL_MARGIN = 10;
constexpr std::int32_t cancel_button_top = 0x46;
constexpr std::uint32_t PUMP_MINIMUM_INTERVAL = 0x10;
constexpr std::uint32_t PUMP_INTERVAL_RENDERING = 8;
constexpr std::uint32_t PUMP_INTERVAL_WAITING = 0x32;


constexpr WindowStyle initial_window_style{};

std::int32_t half_toward_zero(std::int32_t value) {
    return value / 2;
}

}

void ProgressDialog::add_to_content(View& child) {
    auto* const content = content_view_object();
    auto const reference = IntrusivePointer<View>::retained(&child);
    content->add_child_view(&reference);
}

ProgressDialog::ProgressDialog(char const* title, bool cancellable_request, bool compact, bool lowered) : Window(&initial_window_style) {
    cancellable = cancellable_request && !compact;
    last_pump_time = static_cast<std::uint32_t>(System::milliseconds());
    auto window_style = compact ? compact_window_style : regular_window_style;
    if (cancellable) {
        window_style |= WindowStyle::closable;
    }
    auto width = scaled(0x12c);
    auto height = scaled(0x64);
    auto margin = scaled(0x14);
    auto bar_top = scaled(0x28);
    auto label_top = scaled(0x10);
    auto bar_height = std::int32_t{0};
    Point position = {.x = 0, .y = 0};
    IntrusivePointer<Font> compact_font;
    try {
        if (compact) {
            auto const wide = scale() * 350.0f;
            compact_font = skin_font(skin(), head_mounted_display() == nullptr ? "slimprogress" : "slimprogressvr", false, 0);
            if (compact_font.get() != nullptr) {
                bar_top = static_cast<std::int32_t>(std::ceil(compact_font->height() * 1.5f)) + 2;
            }
            auto const screen = *screen_size();
            auto const preferred_width = round_to_integer(wide);
            auto const fractional_width = round_to_integer(static_cast<float>(screen.width) * 0.32f);
            width = std::max(preferred_width, fractional_width);
            bar_height = std::max(round_to_integer(scale() * 10.0f), COMPACT_BAR_MINIMUM);
            height = bar_height + bar_top + scaled(SMALL_MARGIN);
            position = {.x = half_toward_zero(screen.width - width), .y = half_toward_zero(screen.height - height)};
            if (lowered) {
                auto const fraction = !head_mounted_gui_storage ? 0.85f : 0.73f;
                position.y = round_to_integer(fraction * static_cast<float>(screen.height)) - half_toward_zero(height);
            }
            margin = scaled(SMALL_MARGIN);
            label_top = 2;
        }
        set_style(&window_style);
        apply_current_skin();
        if (compact) {
            background_color = 0xa0000000;
        }
        set_title_text(title);
        auto window_callback = IntrusivePointer<RefObject>{new WindowEventCallbackImpl<ProgressDialog>(this, &ProgressDialog::window_event)};
        auto* const callback = window_callback.get();
        set_event_callback(&callback);
        window_callback.reset();
        set_content_rect(&position, width, height);
        text_label = create_label_view();
        auto const left_margin = scaled(SMALL_MARGIN);
        auto const right_margin = scaled(SMALL_MARGIN);
        Attachment attachment{.left = true,
                              .right = true,
                              .top = true,
                              .left_margin = left_margin,
                              .right_margin = right_margin,
                              .top_margin = label_top};
        text_label->set_attachment(attachment);
        text_label->set_horizontal_alignment(LabelAlignment::fill);
        if (compact) {
            text_label->set_foreground_color(0xffffffff);
            if (compact_font.get() != nullptr) {
                text_label->set_font_object(compact_font.get());
            }
        }
        add_to_content((*text_label.get()));
        progress_view = create_progress_view(compact);
        if (bar_height == 0) {
            bar_height = progress_view->default_size.height;
        }
        set_rect((*progress_view.get()), {.x = margin, .y = bar_top, .width = width - margin * 2, .height = bar_height});
        add_to_content((*progress_view.get()));
        if (!cancellable) {
            return;
        }
        cancel_button = create_button_view_with_text("Cancel");
        cancel_button->set_identifier("gui.cancel");
        auto object_callback = IntrusivePointer<RefObject>{new ObjectEventCallbackMemberImpl<ProgressDialog>(this, &ProgressDialog::object_event)};
        cancel_button->set_event_callback(object_callback);
        auto* const button_view = cancel_button.get();
        auto const half_width = scaled(0x28);
        auto const button_x = half_toward_zero(width) - half_width;
        auto const button_y = scaled(cancel_button_top);
        auto const button_width = scaled(0x50);
        set_rect(*button_view, {.x = button_x, .y = button_y, .width = button_width, .height = button_view->default_size.height});
        add_to_content(*button_view);
    } catch (...) {
        set_event_callback_object(nullptr);
        throw;
    }
}

ProgressDialog::~ProgressDialog() {
    set_event_callback_object(nullptr);
}

void ProgressDialog::draw_background(Graphics* graphics) {
    auto const radius = round_to_integer(scale() * static_cast<float>(6));
    Rect const area = {.x = 0, .y = 0, .width = rect.width, .height = rect.height};
    auto const previous_color = graphics->current_color();
    graphics->set_color(0);
    graphics->fill_rect(&area);
    graphics->set_color(0x9a000000);
    graphics->fill_rounded_rect(&area, radius);
    graphics->set_color(previous_color);
}

bool ProgressDialog::window_event(Window* source, WindowEvent type, std::int32_t, Variant const*, Variant const*) {
    if (type == WindowEvent::close_requested) {
        auto const view = source->find_view("gui.cancel");
        if (view.get() == nullptr) {
            return false;
        }
        request_close(true);
        return true;
    }
    if (type != WindowEvent::hidden) {
        return false;
    }
    source->set_event_callback_object(nullptr);
    if (auto* const renderer = Renderer::instance(); renderer != nullptr) {
        renderer->set_progress_indicator(0.0f, false);
    }
    return true;
}

bool ProgressDialog::object_event(GUIObject* source, ObjectEventData const* data) {
    if (data->type != static_cast<std::uint8_t>(ViewEvent::pressed)) {
        return false;
    }
    if (!source->has_identifier("gui.cancel")) {
        return false;
    }
    request_close(true);
    return true;
}

void ProgressDialog::request_close(bool cancelled) {
    auto const held_dialog = IntrusivePointer<ProgressDialog>::retained(this);
    if (!closing) {
        cancel_requested = cancelled;
        closing = true;
        send_hide_event();
    }
    if (!has_flag(style, WindowStyle::closes_without_waiting)) {
        auto const renders_frames = modal_loop_renders_frames();
        if (requests_repaint != 0) {
            do {
                engine::process_messages(!renders_frames);
                if (renders_frames) {
                    engine::Renderer::trigger_pending_frame();
                }
            } while (requests_repaint != 0);
        }
    }
}

void ProgressDialog::wait_until_shown() {
    show();
    auto const renders_frames = modal_loop_renders_frames();
    while (shown == 0 || fading_in != 0 || fading_out != 0) {
        engine::process_messages(!renders_frames);
        if (renders_frames) {
            engine::Renderer::trigger_pending_frame();
        }
    }
}

void ProgressDialog::set_text(char const* new_text) {
    if (new_text == nullptr) {
        return;
    }
    if (text == new_text) {
        return;
    }
    text.assign(new_text);
    dirty = true;
    if (text_label.get() != nullptr) {
        text_label->set_text(text.c_str());
    }
    for (auto const& label : outline_labels) {
        if (label.get() != nullptr) {
            label->set_text(text.c_str());
        }
    }
}

void ProgressDialog::set_progress(double value) {
    auto const clamped = value > 0.0 ? std::fmin(value, 1.0) : 0.0;
    if (clamped == progress) {
        return;
    }
    progress = clamped;
    update();
}

void ProgressDialog::update() {
    auto const current = progress;
    auto bar_extent = 1.0;
    if (auto* const bar = progress_view.get(); bar != nullptr) {
        bar->set_numeric_value(current);
        auto const longest_side = std::max(bar->rect.width, bar->rect.height);
        bar_extent = static_cast<double>(longest_side > 1 ? longest_side : 1);
    }
    auto const percent = round_to_integer(current * bar_extent);
    if (progress_percent != percent) {
        progress_percent = percent;
        dirty = true;
        Renderer::instance()->set_progress_indicator(static_cast<float>(current), true);
    }
    auto const elapsed = static_cast<std::uint32_t>(System::milliseconds()) - last_pump_time;
    if (progress_view.get() != nullptr && progress_view->repaint_when_due()) {
        dirty = true;
    }
    auto const interval = modal_loop_renders_frames() ? PUMP_INTERVAL_RENDERING : PUMP_INTERVAL_WAITING;
    auto const overdue = elapsed >= PUMP_MINIMUM_INTERVAL && dirty;
    if (!overdue && elapsed < interval) {
        return;
    }
    pump_messages();
}

void ProgressDialog::pump(bool forced) {
    auto const now = static_cast<std::uint32_t>(System::milliseconds());
    auto const previous_pump_time = last_pump_time;
    if (progress_view.get() != nullptr && progress_view->repaint_when_due()) {
        dirty = true;
    }
    auto const renders_frames = modal_loop_renders_frames();
    if (!forced) {
        auto const elapsed = now - previous_pump_time;
        auto const interval = renders_frames ? PUMP_INTERVAL_RENDERING : PUMP_INTERVAL_WAITING;
        auto const overdue = elapsed >= PUMP_MINIMUM_INTERVAL && dirty;
        if (!overdue && elapsed < interval) {
            return;
        }
    }
    pump_messages();
}

void ProgressDialog::pump_messages() {
    dirty = false;
    notify_repaint_listeners();
    auto const ended = engine::process_messages(false);
    last_pump_time = static_cast<std::uint32_t>(System::milliseconds());
    if (ended) {
        cancel_requested = true;
    }
}

}
