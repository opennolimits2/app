#include "engine/gui/directory_listing.hpp"

#include "engine/allege.hpp"
#include "engine/file.hpp"
#include "engine/gui/gui_string_edit_dialog.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>

namespace engine::gui {

namespace {

constexpr std::int32_t FOLDER_NAME_LIMIT = 0x14;
constexpr std::int32_t error_message_level = 0xa;

std::string new_folder_name(FilePath const& directory) {
    std::string name = "New Folder";
    FilePath probe = directory;
    probe.append_component(name.c_str());
    for (std::int32_t index = 2; File::path_exists(probe); ++index) {
        name.assign("New Folder ");
        name.append(std::to_string(index));
        probe = directory;
        probe.append_component(name.c_str());
    }
    return name;
}

}

DirectoryListing::~DirectoryListing() = default;

std::size_t DirectoryListing::directory_count() const {
    return directories.size();
}

FileFind* DirectoryListing::directory_at(std::size_t index) const {
    auto const count = directories.size();
    ASSERT_VECTOR_INDEX(index, count);
    return directories[index].get();
}

std::size_t DirectoryListing::file_count() const {
    return files.size();
}

FileFind* DirectoryListing::file_at(std::size_t index) const {
    auto const count = files.size();
    ASSERT_VECTOR_INDEX(index, count);
    return files[index].get();
}

bool DirectoryListing::can_go_up() const {
    if (path.component_count() < 1) {
        return false;
    }
    return !(path.text.size() == 1 && path.text[0] == '/');
}

bool DirectoryListing::is_read_only() {
    if (outdated) {
        list();
    }
    return read_only;
}

void DirectoryListing::list() {
    if (!outdated) {
        return;
    }
    directories.clear();
    files.clear();
    read_only = false;
    auto found = System::find_files(path, "*", true);
    if (found.get() == nullptr) {
        outdated = false;
        return;
    }
    auto cursor = found->sort_chain();
    found.reset();
    while (cursor.get() != nullptr) {
        auto* entry = cursor.get();
        if (entry->type == FileFindType::volume) {
            read_only = true;
        }
        auto& target = entry->type == FileFindType::directory || entry->type == FileFindType::volume ? directories : files;
        target.push_back(cursor);
        cursor = entry->get_next();
    }
    outdated = false;
}

void DirectoryListing::set_path(FilePath const& directory) {
    path.assign(directory);
    outdated = true;
}

bool DirectoryListing::go_up() {
    if (path.component_count() < 1) {
        return false;
    }
    if (path.text.size() == 1 && path.text[0] == '/') {
        return false;
    }
    path.reduce_to_directory();
    outdated = true;
    return true;
}

bool DirectoryListing::create_folder(FilePath& created_path) {
    created_path.clear();
    auto name = new_folder_name(path);
    auto buttons = StringEditFlag::trims_text | StringEditFlag::requires_file_name | StringEditFlag::requires_input;
    if (!StringEditDialog::show_modal(&buttons, "Folder Name", "Name:", name, FOLDER_NAME_LIMIT)) {
        return false;
    }
    JobState job;
    trim(name);
    auto failed = is_blank(name.c_str());
    if (!failed) {
        created_path.assign(path);
        created_path.append_component(name.c_str());
        if (System::create_directory(created_path)) {
            outdated = true;
            list();
            return true;
        }
        created_path.clear();
        job.capture_system_error();
    }
    job.add_error_formatted("Cannot create folder");
    show_job_messages(&job, error_message_level);
    return false;
}

void DirectoryListing::set_path_or_current_directory(FilePath const& directory) {
    if (directory.text.empty()) {
        System::get_current_directory(path);
        outdated = true;
        return;
    }
    path.assign(directory);
    outdated = true;
}

}
