#include "nolimits/terrain_setup_browsers.hpp"

#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "nolimits/application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_library.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/terrain_layer_setup_preview_loader.hpp"
#include "nolimits/terrain_water_setup_preview_loader.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

namespace {

constexpr std::size_t FOOTSTEP_SOUND_BROWSER_INDEX = 6;
constexpr std::size_t WATER_SETUP_BROWSER_INDEX = 7;
constexpr std::size_t LAYERS_SETUP_BROWSER_INDEX = 8;
constexpr std::size_t LAYER_BROWSER_INDEX = 9;
constexpr std::int32_t library_priority = 2;

MultiBrowserDialog* browser_window(BrowserWindows& windows, std::size_t index) {
    return windows[index].get();
}

struct BrowserWindowCreation {
    engine::FilePath settings_path;
    MultiBrowserDialog* dialog = nullptr;

    BrowserWindowCreation(BrowserWindows& windows, std::size_t index, char const* settings_file, engine::JobState& job)
        : settings_path(application_data_path()) {
        settings_path.append_component(settings_file);
        windows[index].reset(new MultiBrowserDialog(settings_path));
        dialog = windows[index].get();
        dialog->load(job);
        if (job.content().has_errors) {
            engine::log_error("Error while creating window: %s\n", job.content().first_error_message.c_str());
            engine::report_error(nullptr, false);
        }
    }
};

}

engine::IntrusivePointer<engine::RefObject> create_layer_setup_preview_loader() {
    return engine::IntrusivePointer<engine::RefObject>{new TerrainLayerSetupPreviewLoader(false)};
}

MultiBrowserDialog* open_footstep_sound_browser() {
    engine::JobState job;
    auto& windows = browser_windows;
    auto* dialog = browser_window(windows, FOOTSTEP_SOUND_BROWSER_INDEX);
    if (dialog == nullptr) {
        BrowserWindowCreation const creation(windows, FOOTSTEP_SOUND_BROWSER_INDEX, "nolimits2_soundbrowser.xml", job);
        dialog = creation.dialog;
        dialog->setup("Select Sound File...", "All supported audio files|*.wav;*.ogg;*.flac|WAV sound file (*.wav)|*.wav|Ogg Vorbis sound file (*.ogg)|*.ogg|FLAC sound file (*.flac)|*.flac||", "nolimits::browsesoundfile", nullptr);
        dialog->add_file_system_and_recent_categories();
        dialog->add_library_category(multi_browser_library_instance.get(), "Sounds", library_priority, true);
    }
    dialog->select_park_base();
    return dialog;
}

MultiBrowserDialog* open_water_setup_browser() {
    engine::JobState job;
    auto& windows = browser_windows;
    auto* dialog = browser_window(windows, WATER_SETUP_BROWSER_INDEX);
    if (dialog == nullptr) {
        BrowserWindowCreation const creation(windows, WATER_SETUP_BROWSER_INDEX, "nolimits2_watersetupbrowser.xml", job);
        dialog = creation.dialog;
        auto const preview_loader = engine::IntrusivePointer<engine::RefObject>{new TerrainWaterSetupPreviewLoader(false)};
        dialog->setup("Select Water Setup file...", terrain_water_file_filter(), "nolimits::browsewatersetup", preview_loader.get());
        dialog->add_file_system_and_recent_categories();
        dialog->add_library_category(multi_browser_library_instance.get(), "Terrain/Water", library_priority, true);
    }
    dialog->select_park_base();
    return dialog;
}

MultiBrowserDialog* open_layers_setup_browser() {
    engine::JobState job;
    auto& windows = browser_windows;
    auto* dialog = browser_window(windows, LAYERS_SETUP_BROWSER_INDEX);
    if (dialog == nullptr) {
        BrowserWindowCreation const creation(windows, LAYERS_SETUP_BROWSER_INDEX, "nolimits2_layersetupbrowser.xml", job);
        dialog = creation.dialog;
        {
            auto const preview_loader = create_layer_setup_preview_loader();
            dialog->setup("Select Terrain Layers Setup File...", terrain_layers_file_filter(), "nolimits::browselayersetup", preview_loader.get());
        }
        dialog->add_file_system_and_recent_categories();
        dialog->add_library_category(multi_browser_library_instance.get(), "Terrain/Setups", library_priority, true);
    }
    dialog->select_park_base();
    return dialog;
}

MultiBrowserDialog* open_layer_browser() {
    engine::JobState job;
    auto& windows = browser_windows;
    auto* dialog = browser_window(windows, LAYER_BROWSER_INDEX);
    if (dialog == nullptr) {
        BrowserWindowCreation const creation(windows, LAYER_BROWSER_INDEX, "nolimits2_layersetupbrowser.xml", job);
        dialog = creation.dialog;
        {
            auto const preview_loader = create_layer_setup_preview_loader();
            dialog->setup("Select Terrain Layer File...", terrain_layer_file_filter(), "nolimits::browselayersetup", preview_loader.get());
        }
        dialog->add_file_system_and_recent_categories();
        dialog->add_library_category(multi_browser_library_instance.get(), "Terrain/Layer", library_priority, true);
    }
    dialog->select_park_base();
    return dialog;
}

}
