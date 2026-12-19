#include "nolimits/park_creation.hpp"

#include "engine/directory_creation.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/system.hpp"
#include "engine/temp_memory.hpp"
#include "nolimits/dynamic_day_sim.hpp"
#include "nolimits/editor_commands.hpp"
#include "nolimits/main.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_loading.hpp"
#include "nolimits/park_session.hpp"

#include <string>

namespace nolimits {

bool create_new_park(engine::JobState& job, engine::FilePath const& path) {
    std::string user_name;
    engine::FilePath directory;
    auto outer_step = job.begin_progress_step(10);
    outer_step.set(1, "Close park");
    unload_park(job);
    outer_step.set(9, "Creating New Park");
    path.get_directory(directory);
    if (engine::create_directory_recursive(job, directory)) {
        auto scene_step = job.begin_progress_step(10);
        scene_step.set(7, "Creating Scene");
        show_park_title(path, false);
        engine::IntrusivePointer<Park> const park{new Park};
        park->set_base_directory(directory);
        park->set_park_file(path);
        park->destroying = true;
        park->create_environment(job, true);
        if (auto* const editor = editor_instance.get(); editor != nullptr) {
            editor->attach_park(park.get());
        }
        engine::release_unused_aligned_memory();
        scene_step.set(2, "Save Park");
        if (engine::System::get_user_name(user_name)) {
            park->author = user_name;
        }
        park->destroying = false;
        set_park(park.get(), true);
        save_editor_park(&job, park.get(), true);
        scene_step.set(1, nullptr);
        {
            auto finishing = job.begin_progress_step(1);
            finishing.set(1, "Finish Loading and Creating");
            if (auto* const main = Main::instance(); main != nullptr) {
                main->notify_park_loaded(job, park.get());
                main->redraw_requested = 1;
            }
            if (application_state() == ApplicationState::editor && park->day_sim != nullptr) {
                park->day_sim->fixed_date_and_time = true;
            }
        }
    }
    update_park_start_view(Park::instance());
    return !job.content().has_errors;
}

}
