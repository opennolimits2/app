#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/shader_program.hpp"
#include "nolimits/enum_choices.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct NL2MatTCModWindow : engine::gui::Dialog {
    NL2MatTCModWindow();

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    engine::TcModStage stage;
    std::int32_t type_index;
    bool controls_ready;
    float rotate_speed;
    std::array<float, 2> scroll_speed;
    std::array<float, 2> scale_factor;
    engine::WaveFunction stretch_wave_function;
    std::array<float, 4> stretch_parameters;
    std::array<float, 4> turbulence_parameters;
    std::array<engine::Vector3<float>, 2> transform;
    std::array<engine::Vector3<float>, 2> object_scale;
    std::array<engine::Vector3<float>, 2> object_offset;
    EnumChoices<engine::TcModType> type_choices;

    void update_type_controls();
};
}
