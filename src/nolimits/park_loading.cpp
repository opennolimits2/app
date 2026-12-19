#include "nolimits/park_loading.hpp"
#include "engine/renderer.hpp"

#include "engine/csv_helper.hpp"
#include "engine/error_object.hpp"
#include "engine/file_permission.hpp"
#include "engine/allege.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/log_function.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/temp_memory.hpp"
#include "nolimits/dynamic_day_sim.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/load_timer.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/no_limits2_park_file.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/park_browser.hpp"
#include "nolimits/park_package.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/used_in_scope.hpp"
#include "nolimits/view_origin.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr engine::Vector3<float> DEFAULT_START_DIRECTION = {.x = 0.0f, .y = 0.0f, .z = -1.0f};
constexpr engine::Vector3<float> DEFAULT_START_UP = {.x = 0.0f, .y = 1.0f, .z = 0.0f};

constexpr std::uint8_t recent_parks_mode = 0;
constexpr std::uint64_t CONTENT_STEP_TOTAL = 9;
constexpr std::uint64_t PARK_LOADED_STEP = 9;
constexpr std::uint64_t CONTENT_OPENED_STEP = 1;
constexpr std::uint64_t CONTENT_LOADED_STEP = 8;
constexpr std::uint64_t FINISHING_STEP_TOTAL = 1;

struct ParkFileScope {
    NoLimits2ParkFile file{false};

    ParkFileScope() = default;

    ParkFileScope(ParkFileScope const&) = delete;
    ParkFileScope& operator=(ParkFileScope const&) = delete;

    NoLimits2ParkFile& park_file() {
        return file;
    }
};

engine::JobFile& job_file_at(engine::JobStateContent& content, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, content.files.size());
    return content.files[index];
}

template <typename Packs>
bool has_pack_identifier(Packs const& packs, std::string const& identifier) {
    for (auto const& pack : packs) {
        if (pack.identifier == identifier) {
            return true;
        }
    }
    return false;
}

UsedPack const* find_pack(std::vector<UsedPack> const& packs, std::string const& identifier) {
    for (auto const& pack : packs) {
        if (pack.identifier == identifier) {
            return &pack;
        }
    }
    return nullptr;
}

void report_text_error(engine::JobState& job, engine::FilePath const& path, char const* suffix) {
    std::string message;
    path.get_text(message);
    message.append(suffix);
    job.add_error(message.c_str());
}

void discard_failed_park(engine::IntrusivePointer<Park> park) {
    park.reset();
    release_park();
    if (auto* renderer = engine::Renderer::instance(); renderer != nullptr) {
        renderer->set_title_suffix("");
    }
    clear_park_modified();
}

void activate_loaded_park(engine::JobState& job, engine::FilePath const& path, engine::IntrusivePointer<Park> const park) {
    set_park(park.get(), true);
    park->destroying = false;
    if (auto* editor = editor_instance.get(); editor != nullptr) {
        editor->attach_park(park.get());
    }
    show_park_title(path, park->read_only);
    {
        auto step = job.begin_progress_step(FINISHING_STEP_TOTAL);
        step.set(FINISHING_STEP_TOTAL, "Finish Loading and Creating");
        if (auto* main = Main::instance(); main != nullptr) {
            main->notify_park_loaded(job, park.get());
            main->redraw_requested = 1;
        }
        if (application_state() == ApplicationState::editor && park->day_sim != nullptr) {
            park->day_sim->fixed_date_and_time = true;
        }
    }
}

bool load_opened_park(engine::JobState& job, engine::FilePath const& path, engine::FilePath& file_name, std::string& extension, engine::IntrusivePointer<engine::File>& file) {
    unload_park(job);
    auto outer_step = job.begin_progress_step(10);
    outer_step.set(PARK_LOADED_STEP, "Load Park");
    UsedInScope used_in;
    used_in.begin(job, path);
    engine::IntrusivePointer<Park> park{new Park};
    park->destroying = true;
    path.get_file_name(file_name.text);
    file_name.get_extension(extension);
    engine::to_lower(extension);
    auto loaded = false;
    if (extension == ".nl2park") {
        loaded = park->load_park_file(job, path, file.get());
    } else if (extension == ".nl2pkg") {
        loaded = park->load_park_package(job, path);
    } else {
        report_text_error(job, file_name, ": Unknown file format");
    }
    outer_step.set(CONTENT_OPENED_STEP, nullptr);
    if (job.content().has_errors) {
        discard_failed_park(std::move(park));
    } else {
        activate_loaded_park(job, path, std::move(park));
    }
    engine::release_unused_aligned_memory();
    file = engine::IntrusivePointer<engine::File>{};
    used_in.end();
    return loaded;
}
}

bool Park::load_park_package(engine::JobState& job, engine::FilePath const& path) {
    auto step = job.begin_progress_step(CONTENT_STEP_TOTAL);
    step.set(CONTENT_OPENED_STEP, nullptr);
    park_package = std::make_unique<ParkPackage>();
    auto* const package = park_package.get();
    if (!package->open(job, path, true)) {
        auto const encrypted = package->encrypted;
        park_package.reset();
        job.add_error(encrypted ? "This park package is encrypted. Encrypted NoLimits 2 packages are not supported anymore."
                                           : "File is not a valid package");
        return false;
    }
    step.set(CONTENT_OPENED_STEP, nullptr);
    engine::FilePath directory = park_package->files_prefix;
    directory.set_protocol("park");
    set_base_directory(directory);
    engine::FilePath file_path = directory;
    file_path.append_path(park_package->park_file);
    read_only = true;
    set_park_file(file_path);
    auto const inner = engine::open_file(file_path);
    if (inner == nullptr) {
        job.add_error("Park could not be loaded");
        return false;
    }
    if (!load(job, inner.get(), false, true)) {
        return false;
    }
    step.set(7, nullptr);
    create_environment(job, true);
    return true;
}

bool Park::load_park_file(engine::JobState& job, engine::FilePath const& path, engine::File* file) {
    auto step = job.begin_progress_step(CONTENT_STEP_TOTAL);
    step.set(CONTENT_OPENED_STEP, nullptr);
    {
        engine::FilePath directory = path;
        directory.reduce_to_directory();
        set_base_directory(directory);
    }
    set_park_file(path);
    if (path.text[0] == '/' || path.protocol_separator() == -1) {
        auto const permission = engine::System::get_file_permission(path);
        if (!permission.failed) {
            read_only = !permission.writable;
        }
    } else {
        read_only = true;
    }
    auto const loaded = load(job, file, false, false);
    step.set(CONTENT_LOADED_STEP, nullptr);
    if (loaded) {
        create_environment(job, false);
    }
    return loaded;
}

bool Park::load(engine::JobState& job, engine::File* file, bool coasters_only, bool from_package) {
    engine::ErrorObjectReference error;
    auto step = job.begin_progress_step(10);
    step.set(CONTENT_OPENED_STEP, "Loading File");
    reset();
    ParkFileScope park_file;
    error = engine::ChunkedFile::load(&park_file.park_file(), file);
    step.set(PARK_LOADED_STEP, "Loading Park");
    if (error == nullptr) {
        error = read_chunks(job, file, &park_file.park_file(), coasters_only, from_package);
    }
    if (error == nullptr) {
        return true;
    }
    job.add_error_object("Cannot load file", error);
    reset();
    return false;
}

bool Park::write_file(engine::JobState* job, engine::File* file, std::vector<UsedPack> const* used_packs, bool collect_packs) {
    ParkFileScope park_file;
    if (used_packs != nullptr && change_list.get() != used_packs) {
        *change_list = *used_packs;
    }
    write_chunks(*job, file->path(), &park_file.park_file(), collect_packs);
    auto error = engine::ChunkedFile::save(&park_file.park_file(), file);
    auto const failed = error != nullptr;
    if (failed) {
        job->add_error_object("Cannot save file", error);
        error.reset();
    }
    return !failed;
}

bool load_park(engine::JobState& job, engine::FilePath const& path) {
    LoadTimer timer("", true, engine::LogLevel::notice);
    engine::FilePath file_name;
    std::string extension;
    auto* editor = editor_instance.get();
    auto previous_cube_map_skip = false;
    if (editor != nullptr) {
        previous_cube_map_skip = editor->skips_reflection_cube_map;
        editor->skips_reflection_cube_map = true;
    }
    auto loaded = false;
    std::string protocol;
    path.get_protocol(protocol);
    if (protocol == "park") {
        report_text_error(job, path, ": File not found");
    } else {
        auto file = engine::open_file(path);
        if (file == nullptr) {
            report_text_error(job, path, ": File not found");
        } else {
            loaded = load_opened_park(job, path, file_name, extension, file);
        }
    }
    if (job.content().has_errors) {
        obtain_park_browser(&recent_parks_mode)->remove_recent(path);
        loaded = false;
    } else {
        if (auto* park = Park::instance(); park != nullptr) {
            report_park_content(job, park);
        }
        obtain_park_browser(&recent_parks_mode)->add_recent_path(path);
    }
    engine::finish_background_jobs(job, false);
    update_park_start_view(Park::instance());
    timer.level = engine::LogLevel::detail;
    timer.stop("fileOpen");
    if (editor != nullptr) {
        editor->skips_reflection_cube_map = previous_cube_map_skip;
        editor->finish_park_load();
    }
    return loaded;
}

void report_park_content(engine::JobState& job, Park* park) {
    auto& content = job.content();
    auto const count = content.files.size();
    if (count == 0) {
        return;
    }
    std::vector<UsedPack> missing_packs;
    std::string protocol;
    for (std::size_t index = 0; index != count; ++index) {
        auto const& path = job_file_at(content, index).path;
        if (path.text[0] != '/' && path.protocol_separator() != -1) {
            path.get_protocol(protocol);
            if (protocol != "intern" && protocol != "base") {
                auto const* pack = find_pack(*park->change_list, protocol);
                if (pack != nullptr && !has_pack_identifier(missing_packs, protocol)) {
                    missing_packs.push_back(*pack);
                }
            }
        }
        job.log_file(index);
    }
    for (auto const& pack : missing_packs) {
        engine::log_warning("A file could not be found or loaded because it requires the not existing Expansion Package '%s'\n", pack.name.c_str());
        if (!pack.install_hint.empty()) {
            engine::log_warning("%s's installation hint: %s\n", pack.name.c_str(), pack.install_hint.c_str());
        }
    }
    content.files.clear();
    content.file_flags.clear();
    auto const previous_message_flag = content.logs_new_messages;
    content.logs_new_messages = false;
    try {
        engine::add_job_warning_formatted(job, "%s", "Some files could not be found or loaded, please check the message console for further information");
    } catch (...) {
        content.logs_new_messages = previous_message_flag;
        throw;
    }
    content.logs_new_messages = previous_message_flag;
}

ViewOrigin Park::start_view_origin() const {
    ViewOrigin origin{};
    origin.blend_transition = true;
    origin.tight_ground_margin = initial_view == InitialView::walk;
    auto const head_mounted = head_mounted_mode();
    float height;
    if (initial_position_enabled != 0) {
        auto const angle_around_x = initial_yaw;
        engine::Matrix4x4<float> rotation;
        rotation.set_rotation_around_y(-initial_pitch);
        rotation.rotate_locally_around_x(-angle_around_x);
        origin.up = {.x = rotation.columns[1].x, .y = rotation.columns[1].y, .z = rotation.columns[1].z};
        origin.direction = {.x = -rotation.columns[2].x, .y = -rotation.columns[2].y, .z = -rotation.columns[2].z};
        origin.position = initial_position;
        if (head_mounted && initial_view != InitialView::walk && editor_instance == nullptr) {
            height = origin.position.y + 0.1f;
            origin.tight_ground_margin = true;
            origin.loose_ground_margin = true;
        } else if (initial_view == InitialView::walk) {
            origin.loose_ground_margin = true;
            height = origin.position.y + 1.0f;
        } else {
            origin.loose_ground_margin = false;
            height = origin.position.y;
        }
    } else {
        if (head_mounted) {
            origin.tight_ground_margin = true;
        }
        origin.up = DEFAULT_START_UP;
        origin.position = {};
        origin.direction = DEFAULT_START_DIRECTION;
        origin.loose_ground_margin = true;
        height = 778.0f;
    }
    origin.position.y = height;
    clamp_view_origin(origin);
    return origin;
}

void update_park_start_view(Park* park) {
    if (park == nullptr || play_views_instance() == nullptr) {
        return;
    }
    auto const origin = park->start_view_origin();
    play_views_instance()->place_camera(&origin.position, &origin.direction, &origin.up);
    play_views_instance()->apply_start_view_mode(origin.tight_ground_margin);
    if (auto* const editor = editor_instance.get(); editor != nullptr) {
        editor->place_cameras(&origin.position, &origin.direction, &origin.up);
    }
}
}
