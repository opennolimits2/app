#include "nolimits/nl2_mat_tc_mod_window.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/main.hpp"
#include "nolimits/nl2mat_wave_window.hpp"

#include <cstdint>
#include <initializer_list>

namespace nolimits {
NL2MatTCModWindow::NL2MatTCModWindow() {
    using engine::TcModType;
    stage.reset();
    controls_ready = false;
    rotate_speed = 1.0f;
    scroll_speed = {1.0f, 1.0f};
    scale_factor = {1.0f, 1.0f};
    stretch_wave_function = engine::WaveFunction::sine;
    stretch_parameters = {0.0f, 1.0f, 0.0f, 1.0f};
    turbulence_parameters = {1.0f, 1.0f, 0.0f, 1.0f};
    transform = {engine::Vector3<float>{.x = 1.0f, .y = 0.0f, .z = 0.0f}, engine::Vector3<float>{.x = 0.0f, .y = 1.0f, .z = 0.0f}};
    object_scale = {engine::Vector3<float>{.x = 1.0f, .y = 0.0f, .z = 0.0f}, engine::Vector3<float>{.x = 0.0f, .y = 0.0f, .z = 1.0f}};
    object_offset = {engine::Vector3<float>{.x = 1.0f, .y = 0.0f, .z = 0.0f}, engine::Vector3<float>{.x = 0.0f, .y = 0.0f, .z = 1.0f}};
    type_choices.add_choice("", TcModType::scroll, true);
    type_choices.add_choice("", TcModType::rotate, false);
    type_choices.add_choice("", TcModType::scale, false);
    type_choices.add_choice("", TcModType::stretch, false);
    type_choices.add_choice("", TcModType::turbulence, false);
    type_choices.add_choice("", TcModType::transform, false);
    type_choices.add_choice("", TcModType::object_scale, false);
    type_choices.add_choice("", TcModType::object_offset, false);
    type_index = type_choices.index_from_value(TcModType::scroll);
    engine::FilePath const layout_path("base:data/gui/editor/scenery/nl2mattcmodwindow.xml");
    load_path(layout_path, true);
}

void NL2MatTCModWindow::update_controls() {
    using engine::TcModType;
    auto* const window = this;
    type_index = type_choices.index_from_value(stage.type);
    window->set_view_visible("dynamicscroll.radiobutton", false);
    auto const& parameters = stage.parameters;
    switch (stage.type) {
    case TcModType::rotate:
        rotate_speed = parameters[0];
        break;
    case TcModType::scale:
        scale_factor = {parameters[0], parameters[1]};
        break;
    case TcModType::scroll:
        scroll_speed = {parameters[0], parameters[1]};
        break;
    case TcModType::stretch:
        stretch_wave_function = stage.wave_function;
        stretch_parameters = {parameters[0], parameters[1], parameters[2], parameters[3]};
        break;
    case TcModType::transform:
        transform[0] = {.x = parameters[0], .y = parameters[1], .z = parameters[2]};
        transform[1] = {.x = parameters[3], .y = parameters[4], .z = parameters[5]};
        break;
    case TcModType::turbulence:
        turbulence_parameters = {parameters[0], parameters[1], parameters[2], parameters[3]};
        break;
    case TcModType::object_scale:
        object_scale[0] = {.x = parameters[0], .y = parameters[1], .z = parameters[2]};
        object_scale[1] = {.x = parameters[3], .y = parameters[4], .z = parameters[5]};
        break;
    case TcModType::object_offset:
        object_offset[0] = {.x = parameters[0], .y = parameters[1], .z = parameters[2]};
        object_offset[1] = {.x = parameters[3], .y = parameters[4], .z = parameters[5]};
        break;
    default:
        break;
    }
    Dialog::update_controls();
    controls_ready = true;
    update_type_controls();
}

void NL2MatTCModWindow::update_type_controls() {
    using engine::TcModType;
    auto* const window = this;
    std::int32_t index = -1;
    if (!window->get_view_integer("type.radiogroup", &index)) {
        return;
    }
    auto const type = type_choices.value_at(index);
    auto const rotate = type == TcModType::rotate;
    auto const scale = type == TcModType::scale;
    auto const stretch = type == TcModType::stretch;
    auto const turbulence = type == TcModType::turbulence;
    auto const transform_type = type == TcModType::transform;
    auto const object_scale_type = type == TcModType::object_scale;
    auto const object_offset_type = type == TcModType::object_offset;
    window->set_view_enabled("rotatespeed.textfield", rotate);
    auto const scroll = type == TcModType::scroll || type == TcModType::dynamic_scroll;
    window->set_enabled_for_all(scroll, {"scrollspeeds.textfield", "scrollspeedt.textfield"});
    window->set_enabled_for_all(scale, {"scalefactors.textfield", "scalefactort.textfield"});
    window->set_view_enabled("stretchsetup.button", stretch);
    window->set_enabled_for_all(turbulence, {"turbspread.textfield", "turbamp.textfield", "turbphase.textfield", "turbfreq.textfield"});
    window->set_enabled_for_all(transform_type,
                                {"transforma.textfield", "transformb.textfield", "transformc.textfield", "transformd.textfield", "transforme.textfield",
                         "transformf.textfield"});
    window->set_enabled_for_all(object_scale_type,
                                {"objscalea.textfield", "objscaleb.textfield", "objscalec.textfield", "objscaled.textfield", "objscalee.textfield",
                         "objscalef.textfield"});
    window->set_enabled_for_all(object_offset_type,
                                {"objposa.textfield", "objposb.textfield", "objposc.textfield", "objposd.textfield", "objpose.textfield", "objposf.textfield"});
}

bool NL2MatTCModWindow::confirm_close(engine::gui::DialogResult reason) {
    using engine::TcModType;
    auto const confirmed = Dialog::confirm_close(reason);
    if (reason != engine::gui::DialogResult::accepted || !confirmed) {
        return confirmed;
    }
    switch (type_choices.value_at(type_index)) {
    case TcModType::rotate:
        stage.set_rotate(rotate_speed);
        break;
    case TcModType::scale:
        stage.set_scale(scale_factor[0], scale_factor[1]);
        break;
    case TcModType::scroll:
        stage.set_scroll(scroll_speed[0], scroll_speed[1]);
        break;
    case TcModType::stretch:
        stage.set_stretch(stretch_wave_function, stretch_parameters[0], stretch_parameters[1], stretch_parameters[2],
                          stretch_parameters[3]);
        break;
    case TcModType::transform:
        stage.set_transform(transform[0], transform[1]);
        break;
    case TcModType::turbulence:
        stage.set_turbulence(turbulence_parameters[0], turbulence_parameters[1], turbulence_parameters[2], turbulence_parameters[3]);
        break;
    case TcModType::object_scale:
        stage.set_object_scale(object_scale[0], object_scale[1]);
        break;
    case TcModType::object_offset:
        stage.set_object_offset(object_offset[0], object_offset[1]);
        break;
    default:
        break;
    }
    controls_ready = false;
    return confirmed;
}

void NL2MatTCModWindow::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    exchange->integer("type.radiogroup", &type_index);
    exchange->float_value("rotatespeed.textfield", &rotate_speed);
    exchange->float_value("scrollspeeds.textfield", &scroll_speed[0]);
    exchange->float_value("scrollspeedt.textfield", &scroll_speed[1]);
    exchange->float_value("scalefactors.textfield", &scale_factor[0]);
    exchange->float_value("scalefactort.textfield", &scale_factor[1]);
    exchange->float_value("turbspread.textfield", &turbulence_parameters[0]);
    exchange->float_value("turbamp.textfield", &turbulence_parameters[1]);
    exchange->float_value("turbphase.textfield", &turbulence_parameters[2]);
    exchange->float_value("turbfreq.textfield", &turbulence_parameters[3]);
    exchange->float_value("transforma.textfield", &transform[0].x);
    exchange->float_value("transformb.textfield", &transform[0].y);
    exchange->float_value("transformc.textfield", &transform[0].z);
    exchange->float_value("transformd.textfield", &transform[1].x);
    exchange->float_value("transforme.textfield", &transform[1].y);
    exchange->float_value("transformf.textfield", &transform[1].z);
    exchange->float_value("objscalea.textfield", &object_scale[0].x);
    exchange->float_value("objscaleb.textfield", &object_scale[0].y);
    exchange->float_value("objscalec.textfield", &object_scale[0].z);
    exchange->float_value("objscaled.textfield", &object_scale[1].x);
    exchange->float_value("objscalee.textfield", &object_scale[1].y);
    exchange->float_value("objscalef.textfield", &object_scale[1].z);
    exchange->float_value("objposa.textfield", &object_offset[0].x);
    exchange->float_value("objposb.textfield", &object_offset[0].y);
    exchange->float_value("objposc.textfield", &object_offset[0].z);
    exchange->float_value("objposd.textfield", &object_offset[1].x);
    exchange->float_value("objpose.textfield", &object_offset[1].y);
    exchange->float_value("objposf.textfield", &object_offset[1].z);
}

bool NL2MatTCModWindow::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::integer_value_changed)) {
        if (!source->has_identifier("type.radiogroup")) {
            return false;
        }
        if (controls_ready) {
            update_type_controls();
        }
        return true;
    }
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        return false;
    }
    if (!source->has_identifier("stretchsetup.button")) {
        return false;
    }
    engine::IntrusivePointer<NL2MATWaveWindow> const wave_window{new NL2MATWaveWindow()};
    wave_window->hides_units = true;
    wave_window->wave_function = stretch_wave_function;
    wave_window->parameters = stretch_parameters;
    if (wave_window->run_modal() == engine::gui::DialogResult::accepted) {
        stretch_wave_function = wave_window->wave_function;
        stretch_parameters = wave_window->parameters;
    }
    return true;
}
}
