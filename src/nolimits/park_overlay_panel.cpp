#include "nolimits/park_overlay_panel.hpp"

#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/properties.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/chosen_files.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_import_coaster.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/texture_browser.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t job_message_level = 10;
constexpr auto VIEW_TYPE_TEXTS = std::to_array<char const*>({"Top and Perspective", "Front", "Back", "Left", "Right"});
constexpr auto HIDDEN_TEST_VIEWS = std::to_array<char const*>({"test1.textfield", "test2.textfield", "test3.textfield", "testset.button", "testget.button"});
constexpr auto PRESET_FILTER = "NoLimits 2 Overlay-Setup (*.nl2ovl)|*.nl2ovl||";
}

ParkOverlayPanel::ParkOverlayPanel() {
    engine::FilePath const layout_path("base:data/gui/editor/park/overlaysettings.xml");
    load_path(layout_path, false);
    if (auto field = find_text_field_view("overlayscale.textfield"); field != nullptr) {
        field->set_number_range(0.0, unit_system()->length_to_unit(100000.0));
    }
}

ParkOverlay& ParkOverlayPanel::selected_overlay() {
    return overlays[static_cast<std::size_t>(selected_type)];
}

void ParkOverlayPanel::update_controls() {
    for (auto const* name : HIDDEN_TEST_VIEWS) {
        set_view_visible(name, false);
    }
    auto const was_updating = updating;
    updating = true;
    if (editor_instance != nullptr && editor_instance->park != nullptr) {
        overlays = editor_instance->park->overlays;
    }
    Dialog::update_controls();
    if (auto combo = find_combo_box_view("overlayviewport.combobox"); combo != nullptr) {
        combo->clear_items(false);
        for (auto const* text : VIEW_TYPE_TEXTS) {
            combo->add_item(text, false);
        }
        combo->refresh_items();
        combo->select_item(static_cast<std::int32_t>(selected_type), true);
    }
    updating = was_updating;
}

void ParkOverlayPanel::exchange_data(engine::gui::DataExchange* exchange) {
    using engine::gui::DataExchangeDirection;
    auto& overlay = selected_overlay();
    auto* const units = unit_system().get();
    exchange->converted_float("overlaycenterx.textfield", &overlay.center.x, units->distance_converter());
    exchange->converted_float("overlaycentery.textfield", &overlay.center.y, units->distance_converter());
    exchange->converted_float("overlaycenterz.textfield", &overlay.center.z, units->distance_converter());
    exchange->converted_float("overlayscale.textfield", &overlay.size, units->distance_converter());
    exchange->float_value("overlayrotation.textfield", &overlay.rotation);
    exchange->set_label_text("overlaycenterxunit.label", units->length_unit_name());
    exchange->set_label_text("overlaycenteryunit.label", units->length_unit_name());
    exchange->set_label_text("overlaycenterzunit.label", units->length_unit_name());
    exchange->set_label_text("overlayscaleunit.label", units->length_unit_name());
    {
        auto const base = park_file_path();
        exchange->path("overlayimage.textfield", base, &overlay.image, engine::gui::PathFieldFlag::validated);
    }
    if (exchange->direction == DataExchangeDirection::to_controls) {
        auto fraction = static_cast<float>(overlay.transparency) / 255.0f;
        exchange->float_value("overlaytransparency.slider", &fraction);
        update_transparency_label(fraction);
        return;
    }
    if (exchange->direction != DataExchangeDirection::from_controls || !exchange->targets_view("overlaytransparency.slider")) {
        return;
    }
    auto fraction = 0.0f;
    exchange->float_value("overlaytransparency.slider", &fraction);
    overlay.transparency = static_cast<std::uint8_t>(std::clamp(engine::round_to_integer(fraction * 255.0f), 0, 255));
}

void ParkOverlayPanel::update_transparency_label(float fraction) {
    auto const percent = std::clamp(engine::round_to_integer(fraction * 100.0f), 0, 100);
    auto const text = std::to_string(percent) + " %";
    set_view_text("overlaytransparency.label", text.c_str());
}

void ParkOverlayPanel::apply_to_park() {
    if (updating || editor_instance == nullptr) {
        return;
    }
    auto* const editor = editor_instance.get();
    if (editor->park == nullptr || editor->park->overlays == overlays) {
        return;
    }
    editor->park->overlays = overlays;
    editor->refresh_coaster_state();
    editor->commit_pending_changes();
    editor->refresh_panels();
}

bool ParkOverlayPanel::confirm_close(engine::gui::DialogResult reason) {
    auto const confirmed = Dialog::confirm_close(reason);
    if (editor_instance != nullptr) {
        editor_instance->commit_pending_changes();
        editor_instance->refresh_panels();
    }
    return confirmed;
}

void ParkOverlayPanel::help_requested() {
    HelpBrowser::open_page("pages/overlays.html");
}

bool ParkOverlayPanel::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    using engine::gui::ViewEvent;
    auto const type = static_cast<ViewEvent>(data->type);
    if (type == ViewEvent::combo_selection_changed) {
        if (!source->has_identifier("overlayviewport.combobox")) {
            return false;
        }
        auto const selected_index = static_cast<std::int32_t>(selected_type);
        if (data->argument == selected_index) {
            return true;
        }
        if (!transfer_data(true, nullptr)) {
            if (auto* const combo = dynamic_cast<engine::gui::ComboBoxView*>(source); combo != nullptr) {
                combo->select_item(selected_index, true);
            }
            return true;
        }
        auto const valid = data->argument >= 0 && data->argument < static_cast<std::int32_t>(VIEW_TYPE_TEXTS.size());
        selected_type = valid ? static_cast<EditorViewType>(data->argument) : EditorViewType::top;
        transfer_data(false, nullptr);
        return true;
    }
    if (type == ViewEvent::edit_committed) {
        if (!source->has_identifier("overlayimage.textfield")) {
            return false;
        }
        transfer_data(true, "overlayimage.textfield");
        apply_to_park();
        return true;
    }
    if (type == ViewEvent::numeric_value_changed) {
        if (source->has_identifier("overlaytransparency.slider")) {
            update_transparency_label(static_cast<float>(engine::gui::object_event_number(data)));
            transfer_data(true, "overlaytransparency.slider");
            apply_to_park();
            return true;
        }
        for (auto const* name : {"overlaycenterx.textfield", "overlaycentery.textfield", "overlaycenterz.textfield", "overlayrotation.textfield", "overlayscale.textfield"}) {
            if (source->has_identifier(name)) {
                transfer_data(true, name);
                apply_to_park();
                return true;
            }
        }
        return false;
    }
    if (type != ViewEvent::pressed) {
        return false;
    }
    if (source->has_identifier("overlaybrowseimage.button")) {
        return browse_image();
    }
    if (source->has_identifier("overlayclear.button")) {
        clear_overlay();
        return true;
    }
    if (source->has_identifier("overlayload.button")) {
        load_preset();
        return true;
    }
    if (source->has_identifier("overlaysave.button")) {
        save_preset();
        return true;
    }
    return false;
}

bool ParkOverlayPanel::browse_image() {
    std::vector<engine::FilePath> chosen;
    MultiBrowserDialog* browser = nullptr;
    {
        auto const base = park_file_path();
        browser = open_texture_browser("Park Base", &base, true, true, true, true);
    }
    engine::FilePath current;
    {
        auto const base = park_file_path();
        get_view_path("overlayimage.textfield", base, &current);
    }
    if (!current.text.empty()) {
        chosen.push_back(current);
    }
    if (browser->run(&chosen, false) != engine::gui::DialogResult::accepted || chosen.empty()) {
        return false;
    }
    selected_overlay().image.assign(chosen.front());
    transfer_data(false, "overlayimage.textfield");
    apply_to_park();
    return true;
}

void ParkOverlayPanel::clear_overlay() {
    set_view_string("overlayimage.textfield", "");
    set_view_numeric("overlaycenterx.textfield", 0.0);
    set_view_numeric("overlaycentery.textfield", 0.0);
    set_view_numeric("overlaycenterz.textfield", 0.0);
    set_view_numeric("overlayscale.textfield", 1.0);
    set_view_numeric("overlayrotation.textfield", 0.0);
    apply_to_park();
}

void ParkOverlayPanel::load_preset() {
    ChosenFiles chosen;
    engine::gui::FileDialogFlag const flags{};
    auto const accepted = [&] {
        engine::FilePath directory;
        return choose_existing_files("Load Overlay File", ".nl2ovl", "nolimits::browseroverlayfile", &directory, PRESET_FILTER, &chosen.files, nullptr, &flags);
    }();
    if (!accepted) {
        return;
    }
    engine::Properties properties;
    engine::JobState job;
    auto file = job.open_file(chosen.files.front(), false);
    if (file != nullptr) {
        std::uint32_t const load_flags = 0;
        if (properties.load_file(job, file.get(), load_flags)) {
            auto& overlay = selected_overlay();
            properties.get_float_by_name("overlaycenterx", overlay.center.x);
            properties.get_float_by_name("overlaycentery", overlay.center.y);
            properties.get_float_by_name("overlaycenterz", overlay.center.z);
            properties.get_float_by_name("overlayrotationdeg", overlay.rotation);
            std::int32_t transparency = overlay.transparency;
            properties.get_int32_by_name("overlaytransparency", transparency);
            overlay.transparency = static_cast<std::uint8_t>(transparency);
            if (auto const* const image_path = properties.find_by_name("overlayimagepath"); image_path != nullptr) {
                overlay.image.set_text(image_path->c_str());
            }
            if (!properties.get_float_by_name("overlayscalex", overlay.size)) {
                overlay.size = 100.0f;
                auto scale = 0.0f;
                if (properties.get_float_by_name("overlayscale", scale) && !overlay.image.text.empty()) {
                    if (auto bitmap = engine::load_bitmap(job, overlay.image); bitmap != nullptr) {
                        overlay.size = scale * static_cast<float>(bitmap->size.width);
                    }
                }
            }
            transfer_data(false, nullptr);
            apply_to_park();
        }
    }
    engine::show_job_messages(&job, job_message_level);
}

void ParkOverlayPanel::save_preset() {
    if (!transfer_data(true, nullptr)) {
        return;
    }
    engine::FilePath target;
    auto const accepted = [&] {
        engine::FilePath directory;
        return choose_file("Save Overlay File", ".nl2ovl", "nolimits::browseroverlayfile", &directory, PRESET_FILTER, &target, nullptr);
    }();
    if (!accepted) {
        return;
    }
    auto const& overlay = selected_overlay();
    engine::Properties properties;
    properties.set_double_by_name("overlaycenterx", static_cast<double>(overlay.center.x));
    properties.set_double_by_name("overlaycentery", static_cast<double>(overlay.center.y));
    properties.set_double_by_name("overlaycenterz", static_cast<double>(overlay.center.z));
    properties.set_double_by_name("overlayscalex", static_cast<double>(overlay.size));
    properties.set_double_by_name("overlayrotationdeg", static_cast<double>(overlay.rotation));
    properties.set_string_by_name("overlayimagepath", overlay.image.text);
    properties.set_int32_by_name("overlaytransparency", overlay.transparency);
    if (auto file = engine::open_normal_file(target); file != nullptr) {
        engine::JobState job;
        properties.save_file(job, file.get());
        engine::show_job_messages(&job, job_message_level);
    }
}
}
