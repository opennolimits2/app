#include "nolimits/park_settings_dialog.hpp"

#include "engine/bitmap_size.hpp"
#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/job_state.hpp"
#include "engine/gui/bitmap_preview_loader.hpp"
#include "nolimits/main.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/texture_browser.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace nolimits {

namespace {

constexpr std::int32_t LARGE_WIDTH = 0x900;
constexpr std::int32_t LARGE_HEIGHT = 0x6c0;

}

std::int32_t ParkSettingsDialog::rounded_dimension(float value) {
    auto const offset = value >= 0.0f ? 0.5f : -0.49999988f;
    auto const rounded = static_cast<std::int32_t>(value + offset);
    return rounded > 1 ? rounded : 1;
}

ParkSettingsDialog::ParkSettingsDialog(bool name_read_only) {
    {
        engine::FilePath const layout_path("base:data/gui/editor/park/parksettings.xml");
        load_path(layout_path, true);
    }
    if (name_read_only) {
        auto field = find_text_field_view("name.textfield");
        if (field.get() != nullptr) {
            field->set_read_only(true);
        }
    }
    set_view_visible("compatiblewithdemo.checkbox", false);
    add_press_handler(press_handlers, "image.button", [this] { browse_preview_image(); });
}

void ParkSettingsDialog::update_controls() {
    Dialog::update_controls();
    update_preview_image();
}

void ParkSettingsDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->string("name.textfield", &name, true);
    exchange->validate_path_effect("name.textfield", false, false, false);
    exchange->string("author.textfield", &author, true);
    exchange->string("description.textfield", &description, false);
    auto loading_position_choice = static_cast<std::int32_t>(loading_position);
    exchange->integer("loadingscreenposition.radiogroup", &loading_position_choice);
    loading_position = static_cast<LoadingPanelPosition>(loading_position_choice);
    {
        auto const base = park_file_path();
        auto const flags = engine::gui::PathFieldFlag::validated;
        exchange->path("image.textfield", base, &preview_image, flags);
    }
    auto* const enabled = &editable;
    exchange->enabled("name.textfield", enabled);
    exchange->enabled("author.textfield", enabled);
    exchange->enabled("description.textfield", enabled);
    exchange->enabled("image.textfield", enabled);
    exchange->enabled("image.button", enabled);
    exchange->enabled("loadingscreenposition.radiogroup", enabled);
}

void ParkSettingsDialog::help_requested() {
    HelpBrowser::open_page("pages/parksettings.html");
}

bool ParkSettingsDialog::handle_action(engine::gui::View* view) {
    if (view->has_identifier("image.textfield")) {
        update_preview_image();
    }
    return false;
}

void ParkSettingsDialog::update_preview_image() {
    engine::FilePath preview;
    engine::JobState job;
    {
        auto const base = park_file_path();
        get_view_path("image.textfield", base, &preview);
    }
    set_view_image(job, "preview.image", preview, true);
}

void ParkSettingsDialog::browse_preview_image() {
    std::vector<engine::FilePath> chosen;
    MultiBrowserDialog* browser = nullptr;
    {
        auto const base = park_file_path();
        browser = open_texture_browser("Park Base", &base, true, true, true, true);
    }
    engine::FilePath current;
    {
        auto const base = park_file_path();
        get_view_path("image.textfield", base, &current);
    }
    if (!current.text.empty()) {
        chosen.push_back(current);
    }
    auto const answer = browser->run(&chosen, false);
    if (answer != engine::gui::DialogResult::accepted || chosen.empty()) {
        return;
    }
    check_preview_image(answer, chosen.front());
    {
        auto const base = park_file_path();
        set_view_path("image.textfield", base, chosen.front(), false, true);
    }
    update_preview_image();
}

void ParkSettingsDialog::check_preview_image(engine::gui::DialogResult, engine::FilePath& path) {
    engine::JobState job;
    engine::FilePath relative;
    {
        auto const base = park_file_path();
        if (base.relative_path_to(path, relative, false)) {
            return;
        }
    }
    auto bitmap = engine::load_bitmap(job, path);
    if (bitmap.get() == nullptr) {
        return;
    }
    auto const width = bitmap->size.width;
    auto const height = bitmap->size.height;
    bool resize_needed = true;
    if (width <= LARGE_WIDTH) {
        resize_needed = height > LARGE_HEIGHT;
        if (bitmap->loaded_from_jpeg &&height < LARGE_HEIGHT + 1) {
            return;
        }
    }
    auto const buttons = engine::gui::MessageDialogFlag::yes_no | engine::gui::MessageDialogFlag::question_icon;
    if (engine::gui::MessageDialog::show_modal("Preview Image", "This image is located outside the park folder and is either uncompressed or very large.\nSelect YES to automatically create a compressed and "
    "smaller image.", &buttons) != engine::gui::DialogResult::answered_yes) {
        return;
    }
    auto saver = engine::create_jpeg_bitmap_loader_and_saver();
    auto target = engine::create_bitmap();
    target->set_size(bitmap->size);
    target->copy_pixels(bitmap->pixels.get(), width, height);
    if (resize_needed) {
        auto const ratio = static_cast<float>(width) / static_cast<float>(height);
        engine::BitmapSize size;
        if (width > LARGE_WIDTH) {
            size = {.width = 0x780, .height = rounded_dimension(1920.0f / ratio)};
        } else {
            size = {.width = rounded_dimension(ratio * 1440.0f), .height = 0x5a0};
        }
        target->resize(size, true, true);
    }
    std::string const extension = saver->extension();
    auto target_path = park_file_path();
    target_path.append_component("preview");
    target_path.append(extension.c_str());
    engine::FilePath chosen;
    engine::IntrusivePointer<engine::gui::BitmapPreviewLoader> const icon_loader{new engine::gui::BitmapPreviewLoader(true)};
    if (choose_file("Save Compressed Preview Image", extension.c_str(), nullptr, &target_path, "JPEG Bitmap (*.jpg)|*.jpg||", &chosen, icon_loader.get())) {
        if (saver->save_to_file(target.get(), chosen, false, false, 0x21) == 0) {
            path.assign(chosen);
        }
    }
}

}
