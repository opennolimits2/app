#include "nolimits/nl2mat_editor_window.hpp"

#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_font_cache.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/slider_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "nolimits/main.hpp"

namespace nolimits {

template <typename Value>
void NL2MATEditorWindow::fill_combo(char const* name, EnumChoices<Value> const& choices) {
    auto combo = find_combo_box_view(name);
    if (combo.get() == nullptr) {
        return;
    }
    combo->clear_items(false);
    for (auto const& choice : choices.choices) {
        combo->add_item(choice.text.c_str(), false);
    }
    combo->refresh_items();
}

void NL2MATEditorWindow::update_controls() {
    auto* const window = this;
    auto slider = window->find_slider_view("glossiness.slider");
    if (slider.get() != nullptr) {
        slider->set_range(0.0, 128.0);
    }
    set_percent_label("glossiness.label", 0);
    set_percent_label("roughness.label", 100);
    set_percent_label("metallic.label", 0);
    fill_combo("transparencymode.combobox", transparency_mode_choices);
    fill_combo("blendsrcfactor.combobox", blend_factor_choices);
    fill_combo("blenddstfactor.combobox", blend_factor_choices);
    if (experimental_features) {
        fill_combo("depthfunc.combobox", depth_function_choices);
    }
    auto font = engine::gui::find_font(0, 1.0f, true, true, false, false);
    if (font.get() != nullptr) {
        auto text_field = window->find_text_field_view("shadertext.textfield");
        if (text_field.get() != nullptr) {
            text_field->set_font_object(font.get());
        }
        text_field = window->find_text_field_view("shaderstatus.textfield");
        if (text_field.get() != nullptr) {
            text_field->set_font_object(font.get());
        }
    }
    fill_combo("shadermode.combobox", shader_mode_choices);
    Dialog::update_controls();
    update_enabled_controls();
}

}
