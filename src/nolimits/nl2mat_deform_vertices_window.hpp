#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/shader_program.hpp"
#include "nolimits/enum_choices.hpp"

#include <cstdint>

namespace nolimits {
struct NL2MATDeformVerticesWindow : engine::gui::Dialog {
    NL2MATDeformVerticesWindow();

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    engine::DeformVerticesStage stage;
    EnumChoices<engine::WaveFunction> wave_function_choices;
    EnumChoices<engine::DeformVerticesType> type_choices;

    void update_parameter_controls();

private:
    float* parameter_for_control(std::int32_t control);
};
}
