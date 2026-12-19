#include "nolimits/coaster_properties_dialog_data.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_tree_item.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/tree_item.hpp"
#include "engine/gui/tree_view.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_properties_dialog.hpp"
#include "nolimits/coaster_properties_state.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/coaster_style_embedded_in_ref_object.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/section.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

CoasterPropertiesDialogData::CoasterPropertiesDialogData() : train_setup() {}

namespace {
constexpr std::int32_t MAXIMUM_CARS_PER_TRAIN = 0x20;
}

void CoasterPropertiesDialogData::fill_from(CoasterPropertiesState const& original, NLCoaster& coaster) {
    style_id = original.style_id;
    coaster.measure_track_summary(&track_summary);
    name = original.name;
    style_name = original.style_name;
    style_settings.assign(original.style_settings);
    heartline_offset_source = static_cast<std::int32_t>(original.heartline_offset_source);
    operating_mode = original.operating_mode;
    auto const displayed_x = unit_system().get()->length_to_unit(original.custom_heartline_offset[0]);
    auto const displayed_y = unit_system().get()->length_to_unit(original.custom_heartline_offset[1]);
    displayed_heartline_offset = {displayed_x, displayed_y};
    custom_friction = original.custom_friction;
    four_dimensional = original.four_dimensional;
    if (&style_option_names != &original.style_option_names) {
        assign_coaster_style_option_names(style_option_names, original.style_option_names.data(),
                                          original.style_option_names.data() + original.style_option_names.size());
    }
    train_setup.assign(original.train_setup);
    style_fixes_car_count = coaster.style->train_shape.fixed_car_count;
    if (style_fixes_car_count) {
        auto const car_count = static_cast<std::int32_t>(coaster.style->train_shape.typical_car_count);
        auto const limited = car_count < MAXIMUM_CARS_PER_TRAIN ? car_count : MAXIMUM_CARS_PER_TRAIN;
        train_setup.cars_per_train = static_cast<std::uint8_t>(limited > 1 ? limited : 1);
    }
    script_collection.assign(original.script_collection);
    friction_model_type = static_cast<std::int32_t>(original.friction_model_type);
    harness_sound = original.harness_sound;
    mute_trains_roll = original.mute_trains_roll;
    friction_bogie_count = coaster.friction_bogie_count(*coaster.style);
}

namespace {
constexpr std::int32_t COASTER_STYLE_COUNT = 0x79;

struct StyleNameOrder {
    bool operator()(std::shared_ptr<CoasterStyle> const& first, std::shared_ptr<CoasterStyle> const& second) const {
        return std::strcmp(first->name.c_str(), second->name.c_str()) < 0;
    }
};
}

bool CoasterPropertiesDialogData::run_dialog(std::vector<NLSection*> const* sections) {
    auto* const created = new CoasterPropertiesDialog(this);
    engine::IntrusivePointer<CoasterPropertiesDialog> const dialog{created};
    {
        auto root = engine::gui::create_tree_item();
        root->set_text_from_literal("Coaster Styles");
        root->open = 1;
        {
            std::vector<std::shared_ptr<CoasterStyle>> styles;
            for (std::int32_t style_index = 0; style_index != COASTER_STYLE_COUNT; ++style_index) {
                auto style = find_coaster_style(static_cast<CoasterStyleId>(style_index), false);
                if (style != nullptr) {
                    styles.push_back(std::move(style));
                }
            }
            std::sort(styles.begin(), styles.end(), StyleNameOrder{});
            for (auto const& style : styles) {
                auto item = engine::gui::create_tree_item();
                item->set_text(style->name);
                auto* const holder = new CoasterStyleEmbeddedInRefObject(style);
                engine::IntrusivePointer<CoasterStyleEmbeddedInRefObject> const holder_reference{holder};
                item->set_user_object(holder);
                root->add_child(item.get());
            }
        }
        auto tree = created->find_tree_view("styles.tree");
        if (tree.get() != nullptr) {
            tree->set_root(root.get());
        }
    }
    auto const selected = find_coaster_style(static_cast<CoasterStyleId>(style_id), true);
    created->select_style(selected);
    if (&created->sections != sections) {
        created->sections.assign(sections->begin(), sections->end());
    }
    auto const result = created->run_modal();
    if (result == engine::gui::DialogResult::accepted) {
        style_id = static_cast<std::int32_t>(created->selected_style->style_id);
    }
    return result == engine::gui::DialogResult::accepted;
}
}
