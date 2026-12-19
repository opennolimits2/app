#include "nolimits/control_panel_layout.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/label_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/scalar_math.hpp"
#include "engine/text_format.hpp"
#include "nolimits/base_two_state_switch_ride_control.hpp"
#include "nolimits/block_indicator_control.hpp"
#include "nolimits/block_manual_advance_backward_control.hpp"
#include "nolimits/block_manual_advance_forward_control.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/bwd_off_fwd_switchable_device.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/control_panel3_state_switch_view.hpp"
#include "nolimits/control_panel7_state_switch_view.hpp"
#include "nolimits/control_panel_button_view.hpp"
#include "nolimits/control_panel_lamp_view.hpp"
#include "nolimits/control_panel_two_state_switch_view.hpp"
#include "nolimits/control_panel_view.hpp"
#include "nolimits/device.hpp"
#include "nolimits/device_backward_off_forward_control.hpp"
#include "nolimits/device_control.hpp"
#include "nolimits/device_on_off_control.hpp"
#include "nolimits/main.hpp"
#include "nolimits/ride_control.hpp"
#include "nolimits/ride_control_button.hpp"
#include "nolimits/ride_control_lamp.hpp"
#include "nolimits/ride_control_lamp_button.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/station_automatic_dispatch_ride_control.hpp"
#include "nolimits/station_dispatch_ride_control.hpp"
#include "nolimits/station_flyer_car_ride_control.hpp"
#include "nolimits/station_gates_ride_control.hpp"
#include "nolimits/station_harness_ride_control.hpp"
#include "nolimits/station_platform_ride_control.hpp"
#include "nolimits/switch_special_track_control.hpp"
#include "nolimits/switchable_device.hpp"
#include "nolimits/train.hpp"
#include "nolimits/train_flyer_car_ride_control.hpp"
#include "nolimits/train_harness_ride_control.hpp"
#include "nolimits/train_lash_ride_control.hpp"
#include "nolimits/train_ride_control.hpp"
#include "nolimits/train_speed_ride_control.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
namespace {

engine::IntrusivePointer<engine::gui::LabelView> create_label(char const* font, char const* text) {
    auto label = engine::gui::create_label_view();
    label->set_font(font);
    if (text != nullptr) {
        label->set_text(text);
    }
    return label;
}

std::int32_t scaled_round(float scaled) {
    auto const rounding = !(scaled >= 0.0f) ? -0.49999988f : 0.5f;
    return static_cast<std::int32_t>(scaled + rounding);
}

engine::gui::Rect label_area(engine::gui::LabelView const* label, std::int32_t x, std::int32_t y) {
    return {.x = x, .y = y, .width = label->rect.width, .height = label->rect.height};
}

void add_title_label(engine::gui::View* container, char const* text, std::int32_t x, std::int32_t y) {
    auto const title = create_label("cplabellarger", text);
    engine::gui::set_rect(*title, {.x = x, .y = y, .width = title->rect.width, .height = title->default_size.height});
    container->add_child(title.get());
}

template <typename Control>
void build_station_views(Control& control, engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout,
                         std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback, engine::gui::BitmapLoader* bitmap_loader,
                         char const* first_text, char const* second_text, char const* title_text) {
    auto const row_height = layout->row_height;
    auto const half = row_height / 2;
    auto const first_label = create_label("cplabel", first_text);
    engine::gui::set_rect(*first_label, label_area(first_label.get(), layout->first_button_x - (half + first_label->rect.width), *cursor + half));
    container->add_child(first_label.get());
    auto const second_label = create_label("cplabel", second_text);
    engine::gui::set_rect(*second_label, label_area(second_label.get(), layout->second_button_x + half, *cursor + half));
    container->add_child(second_label.get());
    auto const title_label = create_label("cplabel", title_text);
    auto const title_width = title_label->rect.width;
    engine::gui::set_rect(*title_label, label_area(title_label.get(), layout->title_x - title_width / 2, *cursor + half));
    container->add_child(title_label.get());
    control.first_button.place(job, event_callback, container, layout, cursor, control_index, 0, ControlPanelColor::orange,
                 layout->first_button_x - half, bitmap_loader);
    control.second_button.place(job, event_callback, container, layout, cursor, control_index, 1, ControlPanelColor::green,
                 layout->second_button_x - half, bitmap_loader);
    *cursor += row_height;
}
}

void StationGatesRideControl::build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t,
                                            std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback,
                                            engine::gui::BitmapLoader* bitmap_loader) {
    build_station_views(*this, job, container, layout, cursor, control_index, event_callback, bitmap_loader, "OPEN", "CLOSE", "GATES");
}

void StationHarnessRideControl::build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t,
                                              std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback,
                                              engine::gui::BitmapLoader* bitmap_loader) {
    build_station_views(*this, job, container, layout, cursor, control_index, event_callback, bitmap_loader, "OPEN", "CLOSE", "HARNESS");
}

void StationPlatformRideControl::build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t,
                                               std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback,
                                               engine::gui::BitmapLoader* bitmap_loader) {
    build_station_views(*this, job, container, layout, cursor, control_index, event_callback, bitmap_loader, "ENGAGE", "DISENGAGE",
                        "FLOOR");
}

void StationFlyerCarRideControl::build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t,
                                               std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback,
                                               engine::gui::BitmapLoader* bitmap_loader) {
    build_station_views(*this, job, container, layout, cursor, control_index, event_callback, bitmap_loader, "UNLOCK", "LOCK", "SEATS");
}

ControlPanelLayout::ControlPanelLayout() {
    auto const first = engine::gui::scale() * 10.0f;
    left_margin = scaled_round(first);
    auto const fifth = engine::gui::scale() * 180.0f;
    first_button_x = scaled_round(fifth);
    auto const sixth = engine::gui::scale() * 240.0f;
    title_x = scaled_round(sixth);
    auto const seventh = engine::gui::scale() * 300.0f;
    second_button_x = scaled_round(seventh);
    auto const eighth = engine::gui::scale() * 420.0f;
    dispatch_second_x = scaled_round(eighth);
    auto const ninth = engine::gui::scale() * 60.0f;
    dispatch_first_x = scaled_round(ninth);
    auto const tenth = engine::gui::scale() * 44.0f;
    dispatch_baseline_offset = scaled_round(tenth);
    auto const eleventh = engine::gui::scale() * 44.0f;
    row_height = scaled_round(eleventh);
    auto const twelfth = engine::gui::scale() * 41.0f;
    button_size = scaled_round(twelfth);
    auto const thirteenth = engine::gui::scale() * 44.0f;
    switch_size = scaled_round(thirteenth);
    auto const fourteenth = engine::gui::scale() * 44.0f;
    lamp_size = scaled_round(fourteenth);
    indent_step = 0x10e;
    row_advance = 0x5a;
}

void StationDispatchRideControl::build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t,
                                               std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback,
                                               engine::gui::BitmapLoader* bitmap_loader) {
    auto const row_height = layout->row_height;
    auto const first_label = create_label("cplabel", "DISPATCH");
    auto const first_half = engine::half_toward_zero(first_label->rect.width);
    auto const first_height = first_label->rect.height;
    engine::gui::set_rect(*first_label, {.x = layout->dispatch_first_x - first_half,
                                    .y = *cursor + ~(first_height + layout->dispatch_baseline_offset),
                                    .width = first_label->rect.width,
                                    .height = first_height});
    container->add_child(first_label.get());
    auto const second_label = create_label("cplabel", "DISPATCH");
    auto const second_half = engine::half_toward_zero(second_label->rect.width);
    auto const second_height = second_label->rect.height;
    engine::gui::set_rect(*second_label, {.x = layout->dispatch_second_x - second_half,
                                     .y = *cursor + ~(second_height + layout->dispatch_baseline_offset),
                                     .width = second_label->rect.width,
                                     .height = second_height});
    container->add_child(second_label.get());
    auto const button_half = engine::half_toward_zero(row_height);
    {
        std::string identifier;
        engine::format_text(identifier, "%d.%d", static_cast<std::int32_t>(control_index), 0);
        auto created = first_button.create(job, event_callback, identifier, bitmap_loader, ControlPanelButtonStyle::button1, ControlPanelColor::green);
        auto* const view = created.get();
        engine::gui::set_rect(*view, {.x = layout->dispatch_first_x - button_half,
                          .y = *cursor - layout->dispatch_baseline_offset,
                          .width = row_height,
                          .height = row_height});
        container->add_child(view);
    }
    {
        std::string identifier;
        engine::format_text(identifier, "%d.%d", static_cast<std::int32_t>(control_index), 1);
        auto created = second_button.create(job, event_callback, identifier, bitmap_loader, ControlPanelButtonStyle::button1, ControlPanelColor::green);
        auto* const view = created.get();
        engine::gui::set_rect(*view, {.x = layout->dispatch_second_x - button_half,
                          .y = *cursor - layout->dispatch_baseline_offset,
                          .width = row_height,
                          .height = row_height});
        container->add_child(view);
    }
    auto const scaled = engine::gui::scale() * 20.0f;
    *cursor += scaled_round(scaled);
    first_button.glow_flash_duration = 0x1388;
    second_button.glow_flash_duration = 0x1388;
}

void StationAutomaticDispatchRideControl::build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout,
                                                        std::int32_t, std::int32_t* cursor, std::size_t control_index,
                                                        engine::RefObject* event_callback, engine::gui::BitmapLoader* bitmap_loader) {
    if (!label.empty()) {
        auto const title = create_label("cplabellarger", label.c_str());
        title->set_horizontal_alignment(engine::gui::LabelAlignment::start);
        engine::gui::set_rect(*title, {.x = layout->left_margin,
                                  .y = *cursor + 2,
                                  .width = title->rect.width,
                                  .height = title->default_size.height});
        container->add_child(title.get());
        auto const title_height = title->rect.height;
        auto const title_scaled = engine::gui::scale() * 4.0f;
        *cursor += scaled_round(title_scaled) + (title_height << 1);
    }
    auto const switch_size = layout->switch_size;
    auto const gap_scaled = engine::gui::scale() * 18.0f;
    auto const manual_label = create_label("cplabel", "MANUAL DISPATCH");
    manual_label->set_horizontal_alignment(engine::gui::LabelAlignment::start);
    auto const gap = scaled_round(gap_scaled);
    engine::gui::set_rect(*manual_label, {.x = layout->title_x - manual_label->rect.width - gap,
                                     .y = *cursor,
                                     .width = manual_label->rect.width,
                                     .height = manual_label->default_size.height});
    container->add_child(manual_label.get());
    auto const auto_label = create_label("cplabel", "AUTO DISPATCH");
    auto_label->set_horizontal_alignment(engine::gui::LabelAlignment::start);
    engine::gui::set_rect(*auto_label, {.x = layout->title_x + gap,
                                   .y = *cursor,
                                   .width = auto_label->rect.width,
                                   .height = auto_label->default_size.height});
    container->add_child(auto_label.get());
    *cursor += auto_label->rect.height;
    engine::IntrusivePointer<engine::gui::View> retained_switch_view;
    {
        std::string identifier;
        engine::format_text(identifier, "%d.%d", static_cast<std::int32_t>(control_index), 0);
        if (switch_view == nullptr) {
            switch_view.reset(new ControlPanelTwoStateSwitchView(job, event_callback, identifier, bitmap_loader));
        }
        retained_switch_view = switch_view;
    }
    auto const value = control_value();
    retained_switch_view->set_integer_value(value);
    engine::gui::set_rect(*retained_switch_view, {.x = layout->title_x - engine::half_toward_zero(switch_size), .y = *cursor, .width = switch_size, .height = switch_size});
    container->add_child(retained_switch_view.get());
    auto const row_scaled = engine::gui::scale();
    *cursor += switch_size + scaled_round(row_scaled);
}

void RideControlLampButton::build_row(engine::JobState* job, engine::RefObject* event_callback, std::string const& identifier,
                                      engine::gui::BitmapLoader* bitmap_loader, ControlPanelColor button_color, ControlPanelColor lamp_color,
                                      ControlPanelLayout const* layout, std::int32_t x, std::int32_t y, engine::gui::View* container,
                                      char const* text) {
    auto created = button.create(job, event_callback, identifier, bitmap_loader, ControlPanelButtonStyle::button3, button_color);
    auto* const button_view = created.get();
    engine::gui::set_rect(*button_view, {.x = x, .y = y, .width = layout->button_size, .height = layout->button_size});
    container->add_child(button_view);
    lamp_view.reset();
    lit = false;
    blink_lit = false;
    blinking = false;
    {
        std::string const empty_identifier;
        lamp_view.reset(new ControlPanelLampView(job, bitmap_loader, lamp_color, empty_identifier));
    }
    auto const lamp = lamp_view;
    engine::gui::set_rect(*lamp, {.x = layout->button_size + x,
                            .y = y,
                            .width = layout->lamp_size,
                            .height = layout->lamp_size});
    container->add_child(lamp.get());
    if (text != nullptr && text[0] != 0) {
        auto const label = create_label("cplabel", text);
        auto const label_height = label->rect.height;
        engine::gui::set_rect(*label, {.x = x + layout->button_size + layout->lamp_size + 3,
                                  .y = y + engine::half_toward_zero(layout->lamp_size) - engine::half_toward_zero(label_height) - 5,
                                  .width = label->rect.width,
                                  .height = label_height});
        container->add_child(label.get());
    }
}

namespace {
template <typename Control>
void build_train_lamp_row(Control& control, engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout,
                          std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback,
                          engine::gui::BitmapLoader* bitmap_loader, char const* text, bool lit) {
    auto const advance_scale = engine::gui::scale();
    auto const x_scale = engine::gui::scale();
    auto const y_scale = engine::gui::scale();
    std::string identifier;
    engine::format_text(identifier, "%d.%d", static_cast<std::int32_t>(control_index), 0);
    auto const y_scaled = y_scale * 0.0f;
    auto const y_offset = scaled_round(y_scaled);
    auto const x_scaled = x_scale * 60.0f;
    auto const x = scaled_round(x_scaled);
    control.lamp_button.build_row(job, event_callback, identifier, bitmap_loader, ControlPanelColor::orange, ControlPanelColor::orange, layout, x, *cursor + y_offset, container, text);
    control.lamp_button.set_lit(lit);
    auto const advance_scaled = advance_scale * 50.0f;
    *cursor += scaled_round(advance_scaled);
}
}

void TrainLashRideControl::build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t,
                                         std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback,
                                         engine::gui::BitmapLoader* bitmap_loader) {
    build_train_lamp_row(*this, job, container, layout, cursor, control_index, event_callback, bitmap_loader, "LASHED TO TRACK",
                         train->lashed_to_track != 0);
}

void TrainHarnessRideControl::build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t,
                                            std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback,
                                            engine::gui::BitmapLoader* bitmap_loader) {
    build_train_lamp_row(*this, job, container, layout, cursor, control_index, event_callback, bitmap_loader, "HARNESS",
                         train->harness_position == 0.0f && train->harness_motion != HarnessMotion::opening);
}

void TrainFlyerCarRideControl::build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t,
                                             std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback,
                                             engine::gui::BitmapLoader* bitmap_loader) {
    build_train_lamp_row(*this, job, container, layout, cursor, control_index, event_callback, bitmap_loader, "FLYING CAR",
                         train->flyer_position == 1.0f);
}

void DeviceOnOffControl::build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout,
                                       std::int32_t indent_level, std::int32_t* cursor, std::size_t control_index,
                                       engine::RefObject* event_callback, engine::gui::BitmapLoader* bitmap_loader) {
    auto const indent_scaled = engine::gui::scale() * static_cast<float>(layout->indent_step * indent_level);
    auto const indent = scaled_round(indent_scaled);
    auto const advance_height = layout->row_advance;
    auto const advance_scale = engine::gui::scale();
    auto const x_scaled = engine::gui::scale() * 60.0f;
    auto const y_scaled = engine::gui::scale() * 20.0f;
    if (!name.empty()) {
        add_title_label(container, name.c_str(), layout->left_margin + indent, *cursor);
    }
    {
        std::string identifier;
        engine::format_text(identifier, "%d.%d", static_cast<std::int32_t>(control_index), 0);
        auto const x = scaled_round(x_scaled) + indent;
        auto const y = scaled_round(y_scaled) + *cursor;
        lamp_button.build_row(job, event_callback, identifier, bitmap_loader, ControlPanelColor::orange, ControlPanelColor::orange, layout, x, y, container, "ON OFF");
    }
    lamp_button.set_lit(device->active);
    auto const advance_scaled = advance_scale * static_cast<float>(advance_height);
    *cursor += scaled_round(advance_scaled);
}

namespace {

enum class AdvanceDirection {
    forward,
    backward,
};

template <typename Control>
void build_manual_advance_row(Control& control, engine::JobState* job, engine::gui::View* container,
                              ControlPanelLayout const* layout, std::int32_t* cursor, std::size_t control_index,
                              engine::RefObject* event_callback, engine::gui::BitmapLoader* bitmap_loader, AdvanceDirection direction) {
    auto const forward = direction == AdvanceDirection::forward;
    auto const label_y_scaled = engine::gui::scale() * 28.0f;
    auto const button_y_scaled = engine::gui::scale() * 9.0f;
    auto const label_x_scaled = engine::gui::scale() * (forward ? 48.0f : 90.0f);
    auto const row_height = layout->row_height;
    auto const button_x_scaled = engine::gui::scale() * (forward ? 47.0f : 90.0f);
    auto& button = control.button;
    button.reset();
    auto const control_kind = forward ? BlockControl::available_first : BlockControl::available_second;
    if (control.node->control_state(static_cast<std::int32_t>(control_kind)) == 0) {
        return;
    }
    auto const label = create_label("cplabel", forward ? "FWD" : "BWD");
    auto const label_x = scaled_round(label_x_scaled);
    auto const label_y = scaled_round(label_y_scaled);
    auto const label_width = label->rect.width;
    engine::gui::set_rect(*label, {.x = forward ? label_x - label_width : row_height + label_x,
                              .y = *cursor + label_y,
                              .width = label_width,
                              .height = label->rect.height});
    container->add_child(label.get());
    engine::IntrusivePointer<ControlPanelButtonView> created;
    {
        std::string identifier;
        engine::format_text(identifier, "%d.%d", static_cast<std::int32_t>(control_index), 0);
        created = button.create(job, event_callback, identifier, bitmap_loader, ControlPanelButtonStyle::button1, ControlPanelColor::blue);
    }
    auto const button_x = scaled_round(button_x_scaled);
    auto const button_y = scaled_round(button_y_scaled);
    auto* const view = created.get();
    engine::gui::set_rect(*view, {.x = button_x, .y = *cursor + button_y, .width = layout->row_height, .height = layout->row_height});
    container->add_child(view);
    button.glow_flash_duration = 0x1388;
}
}

void BlockManualAdvanceForwardControl::build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout,
                                                     std::int32_t, std::int32_t* cursor, std::size_t control_index,
                                                     engine::RefObject* event_callback, engine::gui::BitmapLoader* bitmap_loader) {
    build_manual_advance_row(*this, job, container, layout, cursor, control_index, event_callback, bitmap_loader,
                             AdvanceDirection::forward);
}

void BlockManualAdvanceBackwardControl::build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout,
                                                      std::int32_t, std::int32_t* cursor, std::size_t control_index,
                                                      engine::RefObject* event_callback, engine::gui::BitmapLoader* bitmap_loader) {
    build_manual_advance_row(*this, job, container, layout, cursor, control_index, event_callback, bitmap_loader,
                             AdvanceDirection::backward);
}

void TrainSpeedRideControl::build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t,
                                          std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback,
                                          engine::gui::BitmapLoader* bitmap_loader) {
    auto const advance_scale = engine::gui::scale();
    auto const zero_y_scaled = engine::gui::scale() * 15.0f;
    auto const label_y_scaled = engine::gui::scale() * 52.0f;
    auto const center_x_scaled = engine::gui::scale() * 250.0f;
    auto const speed_y_scaled = engine::gui::scale() * 25.0f;
    auto const backward_gap_scaled = engine::gui::scale() * 3.0f;
    auto const switch_size = layout->switch_size;
    auto const forward_gap_scaled = engine::gui::scale() * 3.0f;
    auto const button_x_scaled = engine::gui::scale() * 60.0f;
    auto const button_y_scaled = engine::gui::scale() * 20.0f;
    if (!label.empty()) {
        add_title_label(container, label.c_str(), layout->left_margin, *cursor);
    }
    {
        std::string identifier;
        engine::format_text(identifier, "%d.%d", static_cast<std::int32_t>(control_index), 0);
        auto const x = scaled_round(button_x_scaled);
        auto const y = *cursor + scaled_round(button_y_scaled);
        lamp_button.build_row(job, event_callback, identifier, bitmap_loader, ControlPanelColor::orange, ControlPanelColor::orange, layout, x, y, container, "MOVE TRAIN");
    }
    auto const backward_label = create_label("cplabel", "BWD");
    auto const center_x = scaled_round(center_x_scaled);
    auto const label_y = scaled_round(label_y_scaled);
    auto const backward_gap = scaled_round(backward_gap_scaled);
    engine::gui::set_rect(*backward_label,
               label_area(backward_label.get(), center_x - backward_label->rect.width - backward_gap, *cursor + label_y));
    container->add_child(backward_label.get());
    auto const forward_label = create_label("cplabel", "FWD");
    auto const forward_gap = scaled_round(forward_gap_scaled);
    engine::gui::set_rect(*forward_label, label_area(forward_label.get(), switch_size + center_x + forward_gap, *cursor + label_y));
    container->add_child(forward_label.get());
    auto const zero_label = create_label("cplabel", "0");
    auto const zero_y = scaled_round(zero_y_scaled);
    engine::gui::set_rect(*zero_label,
               label_area(zero_label.get(), center_x + engine::half_toward_zero(layout->switch_size) - engine::half_toward_zero(zero_label->rect.width), *cursor + zero_y));
    container->add_child(zero_label.get());
    engine::IntrusivePointer<engine::gui::View> view;
    {
        std::string identifier;
        engine::format_text(identifier, "%d.%d", static_cast<std::int32_t>(control_index), 1);
        if (speed_view == nullptr) {
            speed_view.reset(new ControlPanel7StateSwitchView(job, event_callback, identifier, bitmap_loader));
        }
        view = speed_view;
    }
    auto const speed_y = scaled_round(speed_y_scaled);
    engine::gui::set_rect(*view, {.x = center_x, .y = *cursor + speed_y, .width = switch_size, .height = switch_size});
    view->set_integer_value(static_cast<std::int32_t>(train->target_speed));
    container->add_child(view.get());
    auto const advance_scaled = advance_scale * 70.0f;
    *cursor += scaled_round(advance_scaled);
}

void SwitchSpecialTrackControl::build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t,
                                              std::int32_t* cursor, std::size_t control_index, engine::RefObject* event_callback,
                                              engine::gui::BitmapLoader* bitmap_loader) {
    auto const first_label_x_scaled = engine::gui::scale() * 102.0f;
    auto const first_button_x_scaled = engine::gui::scale() * 100.0f;
    auto const second_button_x_scaled = engine::gui::scale() * 150.0f;
    auto const second_label_x_scaled = engine::gui::scale() * 193.0f;
    auto const button_y_scaled = engine::gui::scale() * 10.0f;
    auto const label_y_scaled = engine::gui::scale() * 30.0f;
    auto const advance_scale = engine::gui::scale();
    first_button.reset();
    second_button.reset();
    if (!label.empty()) {
        auto const title = create_label("cplabellarger", label.c_str());
        engine::gui::set_rect(*title, label_area(title.get(), layout->left_margin, *cursor));
        container->add_child(title.get());
    }
    auto const first_label = create_label("cplabel", special_track->first_state_label());
    auto const label_y = scaled_round(label_y_scaled);
    engine::gui::set_rect(*first_label,
               label_area(first_label.get(), scaled_round(first_label_x_scaled) - first_label->rect.width, *cursor + label_y));
    container->add_child(first_label.get());
    auto const button_y = scaled_round(button_y_scaled);
    {
        std::string identifier;
        engine::format_text(identifier, "%d.%d", static_cast<std::int32_t>(control_index), 0);
        auto created = first_button.create(job, event_callback, identifier, bitmap_loader, ControlPanelButtonStyle::button1, ControlPanelColor::blue);
        auto const x = scaled_round(first_button_x_scaled);
        auto* const view = created.get();
        engine::gui::set_rect(*view, {.x = x, .y = *cursor + button_y, .width = layout->row_height, .height = layout->row_height});
        container->add_child(view);
        first_button.glow_flash_duration = 0x1388;
    }
    auto const second_label = create_label("cplabel", special_track->second_state_label());
    engine::gui::set_rect(*second_label, label_area(second_label.get(), scaled_round(second_label_x_scaled), *cursor + label_y));
    container->add_child(second_label.get());
    {
        std::string identifier;
        engine::format_text(identifier, "%d.%d", static_cast<std::int32_t>(control_index), 1);
        auto created = second_button.create(job, event_callback, identifier, bitmap_loader, ControlPanelButtonStyle::button1, ControlPanelColor::blue);
        auto const x = scaled_round(second_button_x_scaled);
        auto* const view = created.get();
        engine::gui::set_rect(*view, {.x = x, .y = *cursor + button_y, .width = layout->row_height, .height = layout->row_height});
        container->add_child(view);
        second_button.glow_flash_duration = 0x1388;
    }
    auto const advance_scaled = advance_scale * 70.0f;
    *cursor += scaled_round(advance_scaled);
}

void BlockIndicatorControl::build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout, std::int32_t,
                                          std::int32_t* cursor, std::size_t, engine::RefObject*, engine::gui::BitmapLoader* bitmap_loader) {
    auto const title_y_scaled = engine::gui::scale() * 0.0f;
    auto const lamp_y_scaled = engine::gui::scale() * 12.0f;
    auto const field_y_scaled = engine::gui::scale() * 23.0f;
    auto const advance_scale = engine::gui::scale();
    auto const lamp_x_scaled = engine::gui::scale() * 157.0f;
    auto const field_x_scaled = engine::gui::scale() * 200.0f;
    auto const field_width_scaled = engine::gui::scale() * 300.0f;
    value_view.reset();
    lamp.reset();
    if (!label.empty()) {
        add_title_label(container, label.c_str(), layout->left_margin, *cursor + scaled_round(title_y_scaled));
    }
    lamp.reset();
    auto const lamp_y = scaled_round(lamp_y_scaled);
    auto const lamp_x = scaled_round(lamp_x_scaled);
    lamp.create(job, bitmap_loader, container,
                {.x = lamp_x, .y = *cursor + lamp_y, .width = layout->lamp_size, .height = layout->lamp_size});
    value_view.reset();
    std::uint32_t const flags = static_cast<std::uint32_t>(engine::gui::TextFieldFlag::read_only) | static_cast<std::uint32_t>(engine::gui::TextFieldFlag::display_only);
    auto const text_field = engine::gui::create_text_field_view(flags, engine::gui::TextFieldValueType::plain);
    value_view = engine::IntrusivePointer<engine::gui::View>::retained(text_field.get());
    text_field->set_read_only(true);
    text_field->set_value_type(engine::gui::TextFieldValueType::plain);
    text_field->set_background_color(0xff000000u);
    engine::gui::set_rect(*text_field, {.x = scaled_round(field_x_scaled),
                                  .y = *cursor + scaled_round(field_y_scaled),
                                  .width = scaled_round(field_width_scaled),
                                  .height = text_field->default_size.height});
    container->add_child(text_field.get());
    auto const advance_scaled = advance_scale * 68.0f;
    *cursor += scaled_round(advance_scaled);
}

void DeviceBackwardOffForwardControl::build_views(engine::JobState* job, engine::gui::View* container, ControlPanelLayout const* layout,
                                                    std::int32_t indent_level, std::int32_t* cursor, std::size_t control_index,
                                                    engine::RefObject* event_callback, engine::gui::BitmapLoader* bitmap_loader) {
    auto const indent_scaled = engine::gui::scale() * static_cast<float>(layout->indent_step * indent_level);
    auto const indent = scaled_round(indent_scaled);
    auto const advance_height = layout->row_advance;
    auto const advance_scale = engine::gui::scale();
    auto const zero_y_scaled = engine::gui::scale() * 15.0f;
    auto const label_y_scaled = engine::gui::scale() * 52.0f;
    auto const center_x_scaled = engine::gui::scale() * 150.0f;
    auto const speed_y_scaled = engine::gui::scale() * 25.0f;
    auto const backward_gap_scaled = engine::gui::scale() * 3.0f;
    auto const switch_size = layout->switch_size;
    auto const forward_gap_scaled = engine::gui::scale() * 3.0f;
    auto const button_x_scaled = engine::gui::scale() * 60.0f;
    auto const button_y_scaled = engine::gui::scale() * 20.0f;
    if (!name.empty()) {
        add_title_label(container, name.c_str(), layout->left_margin + indent, *cursor);
    }
    auto const button_x = scaled_round(button_x_scaled) + indent;
    auto const button_y = scaled_round(button_y_scaled);
    if (!has_speed_switch) {
        std::string identifier;
        engine::format_text(identifier, "%d.%d", static_cast<std::int32_t>(control_index), 0);
        lamp_button.build_row(job, event_callback, identifier, bitmap_loader, ControlPanelColor::orange, ControlPanelColor::orange, layout, button_x, *cursor + button_y, container, "ON OFF");
    } else {
        auto const backward_label = create_label("cplabel", "BWD");
        auto const label_y = scaled_round(label_y_scaled);
        auto const center_x = scaled_round(center_x_scaled) + indent;
        auto const backward_gap = scaled_round(backward_gap_scaled);
        engine::gui::set_rect(*backward_label,
                   label_area(backward_label.get(), center_x - (backward_label->rect.width + backward_gap), *cursor + label_y));
        container->add_child(backward_label.get());
        auto const forward_label = create_label("cplabel", "FWD");
        auto const forward_gap = scaled_round(forward_gap_scaled);
        engine::gui::set_rect(*forward_label, label_area(forward_label.get(), center_x + switch_size + forward_gap, *cursor + label_y));
        container->add_child(forward_label.get());
        auto const zero_label = create_label("cplabel", "0");
        auto const zero_y = scaled_round(zero_y_scaled);
        engine::gui::set_rect(*zero_label, label_area(zero_label.get(), center_x + engine::half_toward_zero(layout->switch_size) - engine::half_toward_zero(zero_label->rect.width),
                                                 *cursor + zero_y));
        container->add_child(zero_label.get());
        engine::IntrusivePointer<engine::gui::View> view;
        {
            std::string identifier;
            engine::format_text(identifier, "%d.%d", static_cast<std::int32_t>(control_index), 1);
            if (speed_view == nullptr) {
                speed_view.reset(new ControlPanel3StateSwitchView(job, event_callback, identifier, bitmap_loader));
            }
            view = speed_view;
        }
        auto const speed_y = scaled_round(speed_y_scaled);
        engine::gui::set_rect(*view, {.x = center_x, .y = *cursor + speed_y, .width = switch_size, .height = switch_size});
        auto const direction = device->direction;
        auto const value = direction == DeviceDirection::backward ? -1 : (direction != DeviceDirection::forward ? 0 : 1);
        view->set_integer_value(value);
        container->add_child(view.get());
        view.reset();
        second_lamp.reset();
        second_lamp.create(job, bitmap_loader, container,
                    {.x = button_x, .y = *cursor + button_y, .width = layout->lamp_size, .height = layout->lamp_size});
    }
    auto const advance_scaled = advance_scale * static_cast<float>(advance_height);
    *cursor += scaled_round(advance_scaled);
}
}
