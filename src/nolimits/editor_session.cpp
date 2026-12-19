#include "nolimits/editor.hpp"

#include "engine/csv_helper.hpp"
#include "engine/directory_creation.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "engine/system.hpp"
#include "nolimits/park.hpp"
#include "nolimits/special_track.hpp"

namespace nolimits {

bool save_editor_park(engine::JobState* job, Park* park, bool interactive) {
    auto const& path = park->park_file();
    if (path.text[0] != '/' && path.protocol_separator() != -1) {
        job->add_error("The requested path is invalid");
        return false;
    }
    engine::FilePath directory(path);
    directory.reduce_to_directory();
    if (!engine::create_directory_recursive(*job, directory)) {
        return false;
    }
    if (interactive && engine::File::path_exists(path)) {
        engine::FilePath backup(path);
        backup.remove_extension();
        backup.append(".nl2park_backup");
        if (engine::File::path_exists(backup)) {
            engine::File::remove_file(backup);
        }
        engine::System::rename_file(path, backup);
    }
    auto const file = engine::open_normal_file(path);
    return park->write_file(job, file.get(), nullptr, false);
}
}
