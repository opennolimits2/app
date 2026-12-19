#pragma once

#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/color.hpp"
#include "engine/hsb_color.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <typeinfo>

namespace engine::gui {
struct CanvasView;
struct DataExchange;
struct Graphics;
struct GUIObject;
struct Window;

enum class DraggedCanvas {
    none,
    hue_saturation,
    brightness,
};

struct ColorDialog : Dialog {
    explicit ColorDialog(std::uint32_t initial_color);
    ~ColorDialog() override;

    using Dialog::handle_object_event;
    bool handle_object_event(GUIObject* source, ObjectEventData const* data) override;
    bool handle_window_event(Window* source, WindowEvent type, std::int32_t argument, Variant const* first, Variant const* second) override;
    void exchange_data(DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(DialogResult reason) override;
    void focus_initial_view() override;

    HsbColor hsb;
    std::uint32_t color = 0;
    std::int32_t displayed_hue = 0;
    std::int32_t displayed_saturation = 0;
    std::int32_t displayed_brightness = 0;
    std::uint32_t cursor_lock = 0;
    DraggedCanvas dragged_canvas = DraggedCanvas::none;
    bool picking = false;
    bool pick_button_locked = false;

    void stop_picking(bool apply);
    void release_pick_cursor();
    void start_picking();
    void refresh();
    void remember_focused_view();
    void update_ral_display();
    void select_ral_code(std::int32_t code);
    void show_ral_menu();
    void edit_channel(char const* view_name, void (PackedColor::*set_channel)(std::uint8_t));
    void apply_hsb(HsbColor const& edited);
    void draw_hue_saturation();
    void draw_brightness();
    void pick_hue_saturation(CanvasView* canvas, std::int32_t x, std::int32_t y);
    void pick_brightness(CanvasView* canvas, std::int32_t x, std::int32_t y);

    static bool choose_color(std::uint32_t* color);
};

void invert_frame(Graphics* graphics, std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height);

}
