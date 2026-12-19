#include "nolimits/application.hpp"

#include "engine/allege.hpp"
#include "engine/engine_init_parameters.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/joined_text.hpp"
#include "nolimits/revision.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/startup_parameters.hpp"
#include "nolimits/version.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/file_path.hpp"

#include <cstddef>
#include <cstdint>
#include <new>
#include <string>
#include <vector>

namespace nolimits {

std::uint32_t version_number() {
    return version_code;
}

void get_version_text(std::string& text) {
    text.clear();
    text.append(application_name);
    text.append(" (");
    text.append(version_text);
    text.append(") Rev ");
    text.append(revision_text);
    text.push_back(' ');
    text.append(platform_name);
}

void complete_static_initialization() {
    static_initialization_completed = true;
}

void check_folder(engine::FilePath const& path, bool report_only) {
    if (engine::File::path_is_directory(path)) {
        return;
    }
    if (!report_only) {
        engine::set_engine_option(engine::EngineOption::crash_report, false);
        engine::report_error("Required files are missing. Make sure this software was installed correctly.", true);
        return;
    }
    engine::System::show_message_box(engine::System::MessageBoxStyle::critical, "CheckFolder failed", path.text.c_str());
    engine::System::show_message_box(engine::System::MessageBoxStyle::informational, "Base path", engine::application_directory().text.c_str());
    engine::System::show_message_box(engine::System::MessageBoxStyle::informational, "Exe path", engine::executable_directory().text.c_str());
}

void check_data_version() {
    auto file = engine::open_file(engine::FilePath("base:data/version.txt"));
    auto matches = false;
    if (file != nullptr && file->open_for_reading()) {
        std::string line;
        file->read_line(line);
        engine::trim(line);
        matches = line == version_text;
        file->close();
    }
    if (matches) {
        return;
    }
    engine::set_engine_option(engine::EngineOption::crash_report, false);
    engine::report_error("Version mismatch in data files detected. Make sure this software was installed correctly.", true);
}

void open_log_file() {
    if (log_file_front_end != nullptr) {
        engine::remove_console_front_end(log_file_front_end.get());
        log_file_front_end.reset();
    }
    engine::FilePath path;
    path.assign(application_data_path());
    path.append_component("nolimits2_log.txt");
    if (engine::File::path_exists(path)) {
        auto previous = application_data_path();
        previous.append_component("nolimits2_log_previous.txt");
        if (!engine::File::path_exists(previous) || engine::File::remove_file(previous)) {
            engine::System::rename_file(path, previous);
        }
    }
    log_file_front_end.reset(new engine::LogFileConsoleFrontEnd(path));
    engine::add_console_front_end(log_file_front_end.get());
}

void check_installation(std::vector<std::string> const& arguments) {
    auto report_only = false;
    if (startup_parameters().show_startup_paths) {
        engine::FilePath current_directory;
        engine::System::get_current_directory(current_directory);
        engine::System::show_message_box(engine::System::MessageBoxStyle::informational, "CurPath", current_directory.text.c_str());
        engine::System::show_message_box(engine::System::MessageBoxStyle::informational, "BasePath", engine::application_directory().text.c_str());
        engine::System::show_message_box(engine::System::MessageBoxStyle::informational, "ExePath", engine::executable_directory().text.c_str());
        for (std::size_t index = 0; index < arguments.size(); ++index) {
            auto title = std::to_string(index);
            title.insert(0, "arg");
            title.append(" (");
            title.append(std::to_string(arguments.size()));
            title.append(" total args)");
            engine::System::show_message_box(engine::System::MessageBoxStyle::informational, title.c_str(), arguments[index].c_str());
        }
        report_only = startup_parameters().show_startup_paths;
    }
    for (auto const* folder : {"data", "cartextures"}) {
        auto path = engine::application_directory();
        path.append_component(folder);
        check_folder(path, report_only);
    }
    engine::FilePath help_directory;
    HelpBrowser::assign_help_directory(help_directory);
    check_folder(help_directory, report_only);
}

std::int32_t start_application_engine(std::vector<std::string> const* arguments) {
    engine::EngineInitParameters parameters;
    parameters.application_name.assign(application_name);
    parameters.application_identifier.assign("com.nolimitscoaster.nolimits2");
    parameters.application_directory = startup_parameters().base_directory;
    parameters.version = version_number();
    static constexpr auto FATAL_ERROR_TITLE = joined_text(application_name, " - Fatal Error");
    parameters.fatal_error_title.assign(FATAL_ERROR_TITLE.data());
    parameters.arguments = arguments;
    parameters.minimum_octree_node_extent = 10.0f;
    parameters.world_half_extents = {.x = 768.0f, .y = 768.0f, .z = 768.0f};
    parameters.clipped_view_distance = 48.0f;
    parameters.developer_mode = developer_mode();
    parameters.vertex_cache_size = 16;
    return engine::start_engine(&parameters);
}

}
