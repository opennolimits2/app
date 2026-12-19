#include "nolimits/main_run.hpp"

#include "engine/file.hpp"
#include "engine/file_find.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "engine/system.hpp"
#include "nolimits/edit_object_draw_object.hpp"
#include "nolimits/frame_averager.hpp"
#include "nolimits/imperial_unit_system.hpp"
#include "nolimits/main.hpp"
#include "nolimits/metric_unit_system.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_library.hpp"
#include "nolimits/packages.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_frame.hpp"
#include "nolimits/rc_sound_layer.hpp"
#include "nolimits/registered_object.hpp"
#include "nolimits/save_game_storage.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/user_interface.hpp"

#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {

namespace {

void prepare_application_data_directory() {
    auto& directory = mutable_application_data_path();
    auto home_fallback = false;
    engine::System::get_special_directory(engine::SpecialDirectory::application_data, directory, &home_fallback);
    if (directory.text.empty()) {
        directory = engine::application_directory();
        return;
    }
    if (home_fallback) {
        std::string name;
        name.push_back('.');
        name.append("com.nolimitscoaster.nolimits2");
        directory.append_component(name.c_str());
    } else {
        directory.append_component("com.nolimitscoaster.nolimits2");
    }
    engine::System::create_directory(directory);
}

void prepare_cache_directory() {
    auto& directory = mutable_cache_base_directory();
    auto home_fallback = false;
    engine::System::get_special_directory(engine::SpecialDirectory::cache, directory, &home_fallback);
    if (directory.text.empty()) {
        directory = mutable_application_data_path();
        return;
    }
    directory.append_component("com.nolimitscoaster.nolimits2");
    engine::System::create_directory(directory);
}

void prepare_documents_directory() {
    auto& directory = default_browser_directory();
    engine::System::get_special_directory(engine::SpecialDirectory::documents, directory, nullptr);
    if (directory.text.empty()) {
        directory = engine::application_directory();
        default_browser_directory_writable = false;
        return;
    }
    auto const writable = test_directory_access(directory, true);
    default_browser_directory_writable = writable;
    if (!writable) {
        return;
    }
    directory.append_component("com.nolimitscoaster.nolimits2");
    engine::System::create_directory(directory);
}

void prepare_optional_directory(engine::FilePath& directory, engine::SpecialDirectory type) {
    directory.clear();
    engine::System::get_special_directory(type, directory, nullptr);
    if (directory.text.empty()) {
        return;
    }
    if (!test_directory_access(directory, true)) {
        directory.clear();
    }
}

void reset_main_flags() {
    stereo_mode() = false;
    head_mounted_mode() = 0;
    head_mounted_view_mirrored = false;
    sound_device_overridden = false;
    head_mounted_user_present.store(false, std::memory_order_release);
    controller_input_active = false;
    head_mounted_pointer_active = false;
    cursor_hidden() = false;
    screen_fade_enabled() = true;
}

}

std::unique_ptr<UnitSystem> create_unit_system(bool imperial) {
    if (imperial) {
        return std::make_unique<ImperialUnitSystem>();
    }
    return std::make_unique<MetricUnitSystem>();
}

bool test_directory_access(engine::FilePath const& directory, bool write) {
    if (!write) {
        if (directory.text.empty() || !engine::File::path_exists(directory)) {
            return false;
        }
        auto const found = engine::System::find_files(directory, "*", true);
        return found.get() != nullptr;
    }
    engine::FilePath const probe_name("nolimits2_3f0af92u_testfile.txt");
    if (directory.text.empty() || !engine::File::path_exists(directory)) {
        return false;
    }
    auto probe = directory;
    probe.append_path(probe_name);
    auto file = engine::open_normal_file(probe);
    if (file == nullptr) {
        return false;
    }
    auto const writable = file->open_for_writing();
    if (writable) {
        file->close();
        engine::File::remove_file(probe);
    }
    return writable;
}

void initialize_application() {
    engine::FilePath library_path;
    prepare_application_data_directory();
    prepare_cache_directory();
    prepare_documents_directory();
    prepare_optional_directory(desktop_directory(), engine::SpecialDirectory::desktop);
    prepare_optional_directory(downloads_directory(), engine::SpecialDirectory::downloads);
    ordered_object_registry().clear();
    unordered_object_registry().clear();
    settings_owner() = std::make_unique<Settings>();
    settings_instance()->reset();
    settings_backup_owner() = std::make_unique<Settings>();
    settings_backup_instance()->reset();
    reset_main_flags();
    used_packs().clear();
    unit_system() = create_unit_system(false);
    library_path = mutable_application_data_path();
    library_path.append_component("nolimits2_library.xml");
    multi_browser_library_instance.reset(new MultiBrowserLibrary);
    {
        engine::JobState job;
        multi_browser_library_instance->load(job, library_path);
        multi_browser_library_instance->loaded = false;
    }
    RCSoundLayer::owner().reset();
    MainCommandQueue::instance_owner().reset();
    FrameAverager::instance_owner() = std::make_unique<FrameAverager>();
    SaveGameStorage::instance_owner() = std::make_unique<SaveGameStorage>();
}

}
