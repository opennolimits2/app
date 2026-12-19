#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/commands/park_command.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
struct Park;
enum class LoadingPanelPosition;

struct ParkSettingsCommand : ParkCommand {
    std::string previous_name;
    std::string previous_author;
    std::string previous_description;
    engine::FilePath previous_preview_image;
    bool previous_demo_compatible;
    LoadingPanelPosition previous_loading_position;
    std::string name;
    std::string author;
    std::string description;
    engine::FilePath preview_image;
    bool demo_compatible;
    LoadingPanelPosition loading_position;
    bool editable = false;
    bool dialog_pending = true;

    ParkSettingsCommand(Park* owner, bool new_editable);
    bool execute(engine::JobState* job_state) override;
    void undo(engine::JobState* job_state) override;
    bool rename_park_files(char const* from, char const* to);

private:
    static void report_path_error(engine::JobState& job, char const* format, engine::FilePath const& path);
    static engine::FilePath park_directory_file(char const* name, char const* extension);
};
}
