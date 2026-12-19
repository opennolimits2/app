#include "nolimits/commands/park_settings_command.hpp"

#include "engine/csv_helper.hpp"
#include "engine/file.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_browser.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/park_settings_dialog.hpp"

#include <cstdint>
#include <cstring>
#include <string>

namespace nolimits {
namespace {
constexpr std::int32_t job_message_level = 10;

constexpr std::uint8_t recent_parks_mode = 0;
}

void ParkSettingsCommand::report_path_error(engine::JobState& job, char const* format, engine::FilePath const& path) {
    std::string text;
    path.get_text(text);
    job.add_error_formatted(format, text.c_str());
}

ParkSettingsCommand::ParkSettingsCommand(Park* owner, bool new_editable) : ParkCommand(owner), editable(new_editable) {
}

engine::FilePath ParkSettingsCommand::park_directory_file(char const* name, char const* extension) {
    auto path = park_file_path();
    path.append_component(name);
    path.append(extension);
    return path;
}

bool ParkSettingsCommand::rename_park_files(char const* from, char const* to) {
    if (std::strcmp(from, to) == 0) {
        return true;
    }
    engine::JobState job;
    auto const new_park = park_directory_file(to, ".nl2park");
    auto const old_park = park_directory_file(from, ".nl2park");
    auto const new_shadow = park_directory_file(to, ".nl2tsm");
    auto const old_shadow = park_directory_file(from, ".nl2tsm");
    auto succeeded = false;
    if (!engine::File::path_exists(old_park)) {
        report_path_error(job, "Cannot rename file: '%s' is not existing", old_park);
    } else if (engine::File::path_exists(new_park)) {
        report_path_error(job, "Cannot rename file: '%s' is already existing", new_park);
    } else if (engine::File::path_exists(old_shadow) && engine::File::path_exists(new_shadow)) {
        report_path_error(job, "Cannot rename file: '%s' is already existing", new_shadow);
    } else {
        auto const shadow_exists = engine::File::path_exists(old_shadow);
        if (shadow_exists && !engine::System::rename_file(old_shadow, new_shadow)) {
            job.capture_system_error();
            job.add_error("Cannot rename shadow-file");
        } else if (!engine::System::rename_file(old_park, new_park)) {
            job.capture_system_error();
            job.add_error("Cannot rename park-file");
            if (shadow_exists) {
                engine::System::rename_file(new_shadow, old_shadow);
            }
        } else {
            auto const has_protocol = new_park.text.front() != '/' && new_park.protocol_separator() != -1;
            park->read_only = has_protocol;
            park->set_park_file(new_park);
            show_park_title(new_park, park->read_only);
            auto* const browser = obtain_park_browser(&recent_parks_mode);
            browser->remove_recent(old_park);
            browser->add_recent_path(new_park);
            succeeded = true;
        }
    }
    engine::show_job_messages(&job, job_message_level);
    return succeeded;
}

bool ParkSettingsCommand::execute(engine::JobState*) {
    if (dialog_pending) {
        set_name("Park Settings");
        bool cancelled = false;
        bool name_changed = false;
        bool author_changed = false;
        bool description_changed = false;
        bool preview_changed = false;
        {
            engine::IntrusivePointer<ParkSettingsDialog> const dialog{new ParkSettingsDialog(park->read_only)};
            engine::FilePath file_name;
            park->park_file().get_file_name(file_name.text);
            file_name.remove_extension();
            previous_name = file_name.text;
            previous_author = park->author;
            previous_description = park->description;
            previous_preview_image.assign(park->preview_image());
            previous_demo_compatible = park->demo_compatible;
            previous_loading_position = park->loading_panel_type;
            dialog->name = previous_name;
            dialog->author = previous_author;
            dialog->description = previous_description;
            dialog->preview_image.assign(previous_preview_image);
            dialog->loading_position = previous_loading_position;
            dialog->editable = editable;
            dialog->demo_compatible = previous_demo_compatible;
            auto const result = dialog->run_modal();
            if (result != engine::gui::DialogResult::accepted || !dialog->editable) {
                cancelled = true;
            } else {
                name = dialog->name;
                author = dialog->author;
                description = dialog->description;
                preview_image.assign(dialog->preview_image);
                loading_position = dialog->loading_position;
                demo_compatible = dialog->demo_compatible;
                name_changed = name != previous_name;
                if (name_changed) {
                    engine::trim(name);
                    name_changed = name != previous_name;
                }
                author_changed = author != previous_author;
                description_changed = description != previous_description;
                preview_changed = preview_image.text != previous_preview_image.text;
            }
            dialog_pending = false;
        }
        if (cancelled) {
            park->changes |= ParkChange::park_settings;
            return false;
        }
        auto const settings_changed = loading_position != previous_loading_position || demo_compatible != previous_demo_compatible;
        if (!(settings_changed || preview_changed || description_changed || author_changed || name_changed)) {
            park->changes |= ParkChange::park_settings;
            return false;
        }
    }
    if (name != previous_name && !rename_park_files(previous_name.c_str(), name.c_str())) {
        park->changes |= ParkChange::park_settings;
        return false;
    }
    park->author = author;
    park->description = description;
    park->preview_image().assign(preview_image);
    park->demo_compatible = demo_compatible;
    park->loading_panel_type = loading_position;
    park->changes |= ParkChange::park_settings;
    return true;
}

void ParkSettingsCommand::undo(engine::JobState*) {
    if (name != previous_name) {
        rename_park_files(name.c_str(), previous_name.c_str());
    }
    park->author = previous_author;
    park->description = previous_description;
    park->preview_image().assign(previous_preview_image);
    park->demo_compatible = previous_demo_compatible;
    park->loading_panel_type = previous_loading_position;
    park->changes |= ParkChange::park_settings;
}
}
