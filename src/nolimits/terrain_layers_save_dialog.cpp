#include "nolimits/terrain_layers_save_dialog.hpp"

#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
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
constexpr std::int32_t MAXIMUM_PREVIEW_HEIGHT = 192;

}

TerrainLayersSaveDialog::TerrainLayersSaveDialog(bool water_setup) : saves_water_setup(water_setup) {
    engine::FilePath const layout_path("base:data/gui/editor/terrain/descriptionandpreviewwindow.xml");
    load_path(layout_path, true);
}

TerrainLayersSaveDialog::~TerrainLayersSaveDialog() = default;

bool TerrainLayersSaveDialog::handle_pressed(engine::gui::GUIObject* source) {
    auto const pressed = source->has_identifier("setpreview.button");
    if (pressed) {
        choose_preview();
    }
    return pressed;
}

void TerrainLayersSaveDialog::choose_preview() {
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
    if (preview == nullptr) {
        preview.reset(new engine::Bitmap());
    }
    auto* const target = preview.get();
    auto const& loaded_size = bitmap->size;
    engine::BitmapSize const limited_size{.width = loaded_size.width < MAXIMUM_PREVIEW_WIDTH ? loaded_size.width : MAXIMUM_PREVIEW_WIDTH,
                                        .height = loaded_size.height < MAXIMUM_PREVIEW_HEIGHT ? loaded_size.height : MAXIMUM_PREVIEW_HEIGHT};
    target->set_size(limited_size);
    auto* const current = preview.get();
    engine::BitmapSize const target_size = current->size;
    bitmap->scale_into(target_size, true, true, current->pixels.get());
    transfer_data(false, "preview.image");
}

void TerrainLayersSaveDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->string("description.textfield", &description, true);
    if (preview != nullptr) {
        exchange->image("preview.image", preview.get());
    }
}

}
