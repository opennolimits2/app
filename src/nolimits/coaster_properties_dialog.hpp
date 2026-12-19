#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "nolimits/car_setup.hpp"
#include "nolimits/coaster_properties_dialog_data.hpp"
#include "nolimits/setup_dialog.hpp"
#include "nolimits/train_slot.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
enum class FrictionModelType;
enum class HeartlineOffsetSource;
struct CoasterStyle;
struct NLSection;
struct UnitSystem;

struct CoasterPropertiesDialog : engine::gui::Dialog {
    explicit CoasterPropertiesDialog(CoasterPropertiesDialogData* new_data);

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    std::vector<NLSection*> sections;
    CoasterPropertiesDialogData* data;
    std::shared_ptr<CoasterStyle> selected_style;
    SetupFrameRateList friction_models;
    SetupOptionList spine_color_schemes;
    SetupOptionList wear_types;
    SetupOptionList harness_sounds;
    std::int32_t style_option_count = 0;
    bool wooden_track = false;
    bool rmc_track = false;
    bool four_dimensional_controls = false;
    bool shows_no_paint_option = false;
    std::string track_style_path;
    std::int32_t selected_train = -1;
    std::int32_t selected_car = -1;
    std::int32_t wear_choice;
    std::int32_t rail_choice;
    std::int32_t friction_choice = 0;
    std::int32_t harness_choice = 0;
    FrictionModelType shown_friction_model;
    HeartlineOffsetSource shown_spline_position;
    bool train_choices_ready = false;
    bool individual_controls_ready = false;
    bool car_choices_ready = false;

    void select_style(std::shared_ptr<CoasterStyle> const& style);
    void fill_spine_color_schemes();
    void fill_wear_and_rail_types();
    void handle_style_selection();
    void update_color_setup_buttons();
    void update_spline_position_offsets();
    void update_entity_name();
    FrictionModelType selected_friction_model() const;
    void update_friction_controls();
    void update_four_dimensional_range();
    void store_individual_controls();
    void fill_train_and_car_choices();
    void load_individual_controls();
    void edit_script_settings();
    void update_style_preview(engine::JobState* job, engine::FilePath const* path);
    TrainSlot& train_slot(std::int32_t train) const;
    bool style_selection_matches(engine::RefObject* object) const;
    void apply_setup_colors(CarSetup* setup, bool all_colors);

private:
    enum class UnitQuantity {
        length,
        speed,
    };

    static void show_unit_label(engine::gui::DataExchange* exchange, char const* name, UnitQuantity quantity, UnitSystem* units, double value);
    static void show_g_force_label(engine::gui::DataExchange* exchange, char const* name, double value);
    static double four_dimensional_minimum();
    static double four_dimensional_maximum();
    static double lower_four_dimensional_bound(double center);
    static double upper_four_dimensional_bound(double center);
    static bool has_zero_car_in(std::shared_ptr<CoasterStyle> const& coaster_style);
    static std::int32_t first_car_index(std::shared_ptr<CoasterStyle> const& coaster_style);
};

}
