#include "nolimits/element_save_dialog.hpp"

#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/job_state.hpp"
#include "engine/gui/bitmap_preview_loader.hpp"
#include "nolimits/chosen_files.hpp"
#include "nolimits/editor_import_coaster.hpp"
#include "nolimits/multi_browser.hpp"

#include <cstdint>
#include <memory>
#include <new>
#include <utility>

namespace nolimits {

namespace {

constexpr std::int32_t MAXIMUM_PREVIEW_WIDTH = 256;

}

SaveNoLimits2ElementDialog::SaveNoLimits2ElementDialog() {
    engine::FilePath const layout_path("base:data/gui/editor/element/saveelementwindow.xml");
    load_path(layout_path, true);
}

SaveNoLimits2ElementDialog::~SaveNoLimits2ElementDialog() = default;

void SaveNoLimits2ElementDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->string("description.textfield", &description, true);
    if (preview != nullptr) {
        exchange->image("preview.image", preview.get());
    }
}

void SaveNoLimits2ElementDialog::update_controls() {
    auto const image_view = find_image_view("preview.image");
    if (image_view.get() != nullptr) {
        image_view->set_keep_proportions(true);
    }
    Dialog::update_controls();
}

bool SaveNoLimits2ElementDialog::handle_pressed(engine::gui::GUIObject* source) {
    auto const pressed = source->has_identifier("setpreviewimage.button");
    if (pressed) {
        choose_preview();
    }
    return pressed;
}

void SaveNoLimits2ElementDialog::choose_preview() {
    engine::IntrusivePointer<engine::gui::BitmapPreviewLoader> loader{new engine::gui::BitmapPreviewLoader(true)};
    ChosenFiles chosen;
    engine::gui::FileDialogFlag const flags{};
    auto const accepted = [&] {
        engine::FilePath directory;
        return choose_existing_files("Select Preview Image", nullptr, "nolimits::browsepreviewimage", &directory, bitmap_file_filter(false), &chosen.files,
                                     loader.get(), &flags);
    }();
    if (!accepted || chosen.files.size() != 1) {
        return;
    }
    engine::JobState job;
    auto bitmap = engine::load_bitmap(job, chosen.files[0]);
    if (bitmap.get() == nullptr) {
        return;
    }
    auto const loaded_width = bitmap->size.width;
    auto const loaded_height = bitmap->size.height;
    if (preview == nullptr) {
        preview.reset(new engine::Bitmap());
    }
    auto* const target = preview.get();
    auto const aspect = static_cast<float>(loaded_width) / static_cast<float>(loaded_height);
    auto const limited_width = bitmap->size.width < MAXIMUM_PREVIEW_WIDTH ? bitmap->size.width : MAXIMUM_PREVIEW_WIDTH;
    auto const scaled_height = static_cast<float>(limited_width) / aspect;
    auto const rounding_bias = !(scaled_height >= 0.0f) ? -0.49999988f : 0.5f;
    auto const rounded_height = static_cast<std::int32_t>(scaled_height + rounding_bias);
    engine::BitmapSize const limited_size{.width = limited_width, .height = rounded_height > 1 ? rounded_height : 1};
    target->set_size(limited_size);
    auto* const current = preview.get();
    engine::BitmapSize const target_size = current->size;
    bitmap->scale_into(target_size, true, true, current->pixels.get());
    transfer_data(false, "preview.image");
}

}
