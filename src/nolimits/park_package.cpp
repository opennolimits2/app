#include "nolimits/park_package.hpp"

#include "engine/csv_helper.hpp"
#include "engine/directory_creation.hpp"
#include "engine/embedded_bitmap.hpp"
#include "engine/error_object.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/file_system_manager.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/mutex.hpp"
#include "engine/mutex_scope.hpp"
#include "engine/package_file_system.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "engine/zip_file_system.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/park_session.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <utility>

namespace nolimits {

bool ParkPackage::assign_valid_path(engine::XMLTagElement const* parent, char const* name, engine::FilePath& path) {
    auto const* const tag = parent->find_tag_element(name);
    if (tag == nullptr) {
        return false;
    }
    auto const* const text = tag->text();
    if (text == nullptr || !engine::FilePath::is_valid_text(text->c_str())) {
        return false;
    }
    path.set_text(text->c_str());
    return true;
}

bool ParkPackage::mount_package(engine::FilePath const& path) {
    if (file_system != nullptr) {
        return false;
    }
    auto const file = engine::open_file(path);
    if (file == nullptr) {
        return false;
    }
    file_system.reset(new engine::ZipFileSystem(file.get()));
    auto const available = file_system->is_available();
    if (!available) {
        file_system.reset();
        return false;
    }
    file_system->set_name("park");
    package_path.assign(path);
    return true;
}

void ParkPackage::register_file_system() {
    if (mounted) {
        return;
    }
    auto& manager = engine::FileSystemManager::instance();
    engine::MutexScope const scope{manager.mutex};
    manager.add_file_system(file_system.get(), true);
    mounted = true;
}

bool ParkPackage::read_index(engine::JobState& job) {
    description.clear();
    preview_image.clear();
    park_file.clear();
    files_prefix.clear();
    embedded_preview_image.reset();
    loading_panel_at_bottom = false;
    engine::FilePath index_path;
    index_path.text = "index.xml";
    auto const file = file_system->open(index_path, true);
    if (file == nullptr) {
        return false;
    }
    engine::XMLDocumentScope document;
    auto const error = document.document.load(file.get());
    if (error != nullptr) {
        job.add_load_error(error);
        return false;
    }
    auto const* const root = document.document.root.get();
    if (root == nullptr || root->name != "root") {
        return false;
    }
    auto const* const park = root->find_tag_element("park");
    if (park == nullptr) {
        return false;
    }
    auto const has_park_file = assign_valid_path(park, "parkfile", park_file);
    auto embedded = engine::load_embedded_bitmap(job, park, "embeddedpreviewimage");
    if (embedded.get() != nullptr) {
        embedded_preview_image = embedded;
    }
    assign_valid_path(park, "previewimage", preview_image);
    if (auto const* const tag = park->find_tag_element("description")) {
        if (auto const* const text = tag->text()) {
            description = *text;
        }
    }
    if (auto const* const tag = park->find_tag_element("loadingpaneltype")) {
        if (auto const* const text = tag->text()) {
            if (engine::string_equals(*text, "bottom")) {
                loading_panel_at_bottom = true;
            } else if (engine::string_equals(*text, "center")) {
                loading_panel_at_bottom = false;
            }
        }
    }
    auto const has_files_prefix = assign_valid_path(park, "filesprefix", files_prefix);
    encrypted = false;
    if (auto const* const tag = park->find_tag_element("encrypted")) {
        if (auto const* const text = tag->text()) {
            encrypted = std::strcmp(text->c_str(), "true") == 0;
        }
    }
    entries.clear();
    auto iterator = park->tag_elements("coaster");
    while (auto* const tag = iterator.next()) {
        auto& entry = entries.emplace_back();
        tag->get_tag_text("name", entry.name);
        engine::trim(entry.name);
        tag->get_tag_text("description", entry.description);
        std::int32_t style_id;
        if (tag->get_tag_int32("coasterstyleid", style_id)) {
            entry.style_id = style_id;
            entry.has_style_id = true;
        }
        engine::trim(entry.description);
    }
    return has_park_file && has_files_prefix && !encrypted;
}

bool ParkPackage::open(engine::JobState& job, engine::FilePath const& path, bool mounts) {
    if (!mount_package(path)) {
        return false;
    }
    if (!read_index(job)) {
        return false;
    }
    if (mounts) {
        register_file_system();
    }
    return true;
}

void ParkPackage::unregister_file_system() {
    if (!mounted) {
        return;
    }
    auto& manager = engine::FileSystemManager::instance();
    engine::MutexScope const scope{manager.mutex};
    manager.remove_file_system(file_system.get());
    mounted = false;
}

bool ParkPackage::close() {
    unregister_file_system();
    file_system.reset();
    embedded_preview_image.reset();
    loading_panel_at_bottom = true;
    description.clear();
    preview_image.clear();
    park_file.clear();
    files_prefix.clear();
    return true;
}

ParkPackage::~ParkPackage() {
    close();
}

namespace {
constexpr std::uint64_t PROGRESS_COUNT = 1;

std::int64_t file_system_file_count(engine::FileSystem* system) {
    return static_cast<engine::PackageFileSystem*>(system)->file_count();
}

engine::IntrusivePointer<engine::File> file_system_open_file_at(engine::FileSystem* system, std::uint64_t index) {
    return static_cast<engine::PackageFileSystem*>(system)->open_file_at(static_cast<std::int64_t>(index));
}
}

bool ParkPackage::extract(engine::JobState& job, engine::FilePath const& package_path, engine::FilePath const& directory) {
    engine::FilePath prefix_components;
    engine::FilePath entry_path;
    engine::FilePath entry_name;
    engine::FilePath relative_directory;
    engine::FilePath destination;
    engine::FilePath parent_directory;
    engine::FilePath directory_name;
    ParkPackage package;
    if (!package.open(job, package_path, false)) {
        std::string path_text;
        package_path.get_text(path_text);
        std::string text;
        engine::format_text(text, "Cannot open package: %s", path_text.c_str());
        job.add_error(text.c_str());
        return !job.content().has_errors;
    }
    parent_directory.assign(directory);
    parent_directory.reduce_to_directory();
    directory.get_file_name(directory_name.text);
    if (engine::create_directory_recursive(job, parent_directory)) {
        auto const prefix_count = package.files_prefix.component_count();
        auto const total_count = static_cast<std::uint64_t>(file_system_file_count(package.file_system.get()));
        for (std::uint64_t index = 0; index != total_count; ++index) {
            auto const source = file_system_open_file_at(package.file_system.get(), index);
            auto* const file = source.get();
            if (file->path().component_count() <= prefix_count) {
                continue;
            }
            file->path().get_components(0, prefix_count, prefix_components.text);
            if (prefix_components.text == package.files_prefix.text) {
                entry_path.assign(file->path());
                entry_path.get_file_name(entry_name.text);
                entry_path.get_components(prefix_count, entry_path.component_count() + ~prefix_count, relative_directory.text);
                destination.assign(parent_directory);
                destination.append_path(relative_directory);
                engine::create_directory_recursive(job, destination);
                destination.append_path(entry_name.text == package.park_file.text ? directory_name : entry_name);
                auto const target = engine::open_normal_file(destination);
                if (!target->copy_from(*file)) {
                    job.capture_system_error();
                    std::string path_text;
                    destination.get_text(path_text);
                    std::string text;
                    engine::format_text(text, "Cannot extract file: %s", path_text.c_str());
                    job.add_error(text.c_str());
                }
            }
            auto step = job.begin_progress_step(total_count);
            step.set(PROGRESS_COUNT, nullptr);
        }
    }
    package.close();
    return !job.content().has_errors;
}
}
