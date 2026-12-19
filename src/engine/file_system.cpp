#include "engine/file_system.hpp"

#include "engine/allege.hpp"
#include "engine/engine_option.hpp"
#include "engine/fatal_error.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system_alias_order.hpp"
#include "engine/file_system_manager.hpp"
#include "engine/intern/normal_file.hpp"
#include "engine/log_function.hpp"
#include "engine/mutex_scope.hpp"
#include "engine/normal_file_system.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/wildcard.hpp"
#include "engine/zip_file_system.hpp"

#include <algorithm>
#include <clocale>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace engine {

namespace {

IntrusivePointer<File> create_normal_file(FilePath const& path, FilePath const& system_path) {
    return IntrusivePointer<File>{new intern::NormalFile(path, system_path, true)};
}

bool same_texts(std::string const& left, std::string const& right, bool case_insensitive) {
    if (case_insensitive) {
        return compare_case_insensitive_utf8(left.c_str(), right.c_str()) == 0;
    }
    return left == right;
}

}

FileSystem::FileSystem() = default;

FileSystem::~FileSystem() = default;

void FileSystem::add_alias(FilePath const& alias, FilePath const& target, bool case_insensitive) {
    if (case_insensitive) {
        FilePath lowered(alias);
        to_lower(lowered.text);
        auto const found = aliases.find(lowered);
        if (found != aliases.end()) {
            aliases.erase(found);
        }
        aliases.emplace(lowered, target);
        return;
    }
    auto const found = aliases.find(alias);
    if (found != aliases.end()) {
        aliases.erase(found);
    }
    aliases.emplace(alias, target);
}

bool FileSystem::resolve_alias(FilePath& path, bool case_insensitive) const {
    if (aliases.empty()) {
        return false;
    }
    if (case_insensitive) {
        FilePath lowered(path);
        to_lower(lowered.text);
        auto const found = aliases.find(lowered);
        if (found == aliases.end()) {
            return false;
        }
        path = found->second;
        return true;
    }
    auto const found = aliases.find(path);
    if (found == aliases.end()) {
        return false;
    }
    path = found->second;
    return true;
}

void FileSystem::set_name(char const* text) {
    name.assign(text);
}

std::string const& FileSystem::get_name() const {
    return name;
}

IntrusivePointer<File> NormalFileSystem::open(FilePath const& path, bool case_insensitive) const {
    FilePath full;
    if (path.is_absolute()) {
        full = path;
    } else {
        FilePath relative(path);
        relative.remove_protocol();
        if (!remove_mount_point(relative, case_insensitive)) {
            return {};
        }
        full = root;
        if (!full.append_path(relative)) {
            return {};
        }
    }
    if (!System::path_exists(full)) {
        return {};
    }
    return create_normal_file(path, full);
}

FileFindReference NormalFileSystem::find_files(FilePath const& directory, char const* pattern, bool case_insensitive) const {
    std::string protocol;
    directory.get_protocol(protocol);
    if (!same_texts(protocol, get_name(), case_insensitive)) {
        return {};
    }
    FilePath stripped(directory);
    stripped.remove_protocol();
    if (!remove_mount_point(stripped, case_insensitive)) {
        return {};
    }
    FilePath full(root);
    full.append_path(stripped);
    return System::find_files(full, pattern, case_insensitive);
}

FileFindReference ZipFileSystem::find_files(FilePath const& directory, char const* pattern, bool case_insensitive) const {
    FileFindReference result;
    std::string protocol;
    FilePath components;
    FilePath entry_name;
    directory.get_protocol(protocol);
    if (!same_texts(protocol, get_name(), case_insensitive)) {
        return result;
    }
    MutexScope const scope(mutex);
    FilePath stripped(directory);
    stripped.remove_protocol();
    auto const depth = stripped.component_count();
    auto const count = zip_file.file_count();
    FileFindReference tail;
    for (std::int64_t index = 0; index < count; ++index) {
        auto const* info = zip_file.file_info(index);
        if (info == nullptr) {
            continue;
        }
        auto const remaining = info->name.component_count() - depth;
        if (remaining <= 0) {
            continue;
        }
        info->name.get_components(0, depth, components.text);
        auto const difference = case_insensitive ? components.compare_case_insensitive(stripped) : components.compare_case_sensitive(stripped);
        if (difference != 0) {
            continue;
        }
        auto const is_directory = remaining > 1 || info->is_directory;
        info->name.get_components(depth, 1, entry_name.text);
        if (!wildcard_match(entry_name.text.c_str(), pattern, case_insensitive)) {
            continue;
        }
        info->name.get_components(0, depth + 1, components.text);
        components.set_protocol(protocol.c_str());
        components.get_file_name(entry_name.text);
        if (is_directory) {
            auto listed = false;
            for (auto const* entry = result.get(); entry != nullptr; entry = entry->next.get()) {
                if (entry->type == FileFindType::directory && same_texts(entry->name, entry_name.text, case_insensitive)) {
                    listed = true;
                    break;
                }
            }
            if (listed) {
                continue;
            }
        }
        auto* created = new FileFind(is_directory ? FileFindType::directory : FileFindType::file, entry_name.text, components.text, entry_name.text);
        FileFindReference found(created);
        if (result.get() == nullptr) {
            result = FileFindReference::retained(created);
        } else {
            tail->set_next(created);
        }
        tail = FileFindReference::retained(created);
    }
    return result;
}

void FileSystemManager::add_packages(char const* name, FilePath const& directory, std::initializer_list<char const*> patterns, bool report_corrupted) {
    std::vector<FilePath> paths;
    for (auto const* pattern : patterns) {
        collect_package_paths(directory, pattern, paths);
    }
    file_systems.reserve(paths.size());
    for (auto const& path : paths) {
        auto archive = create_normal_file(path, path);
        if (archive == nullptr) {
            continue;
        }
        FileSystemReference system(new ZipFileSystem(archive.get()));
        if (system->is_available()) {
            std::string text;
            path.get_text(text);
            log_leveled(LogLevel::system, "Found valid package: %s\n", text.c_str());
            system->set_name(name);
            file_systems.push_back(system);
            continue;
        }
        if (report_corrupted) {
            std::string message;
            message.assign("Corrupted file detected:\n");
            {
                std::string text;
                path.get_text(text);
                message.append(text.data(), text.size());
            }
            message.append("\nPlease reinstall the latest update. ");
            message.append(" If that does not make a difference, ");
            message.append("try reinstalling the application.");
            set_engine_option(EngineOption::crash_report, false);
            report_error(message.c_str(), false);
        }
    }
}

IntrusivePointer<File> FileSystemManager::open_file(FilePath const& path) const {
    IntrusivePointer<File> result;
    std::string protocol;
    FilePath final_path;
    std::vector<FilePath> visited;
    final_path = path;
    while (resolve_once(final_path)) {
        if (std::any_of(visited.begin(), visited.end(), [&](FilePath const& seen) {
                auto const compared = case_insensitive ? seen.compare_case_insensitive(final_path) : seen.compare_case_sensitive(final_path);
                return compared == 0;
            })) {
            log_warning("Warning: recursive alias detected: %s\n", final_path.text.c_str());
            break;
        }
        visited.push_back(final_path);
    }
    final_path.get_protocol(protocol);
    for (auto system = file_systems.end(); system != file_systems.begin();) {
        --system;
        auto const* file_system = system->get();
        if (!protocol.empty() && !same_texts(protocol, file_system->get_name(), case_insensitive)) {
            continue;
        }
        result = file_system->open(final_path, case_insensitive);
        if (result == nullptr) {
            continue;
        }
        ASSERT(result->path().compare_case_sensitive(final_path) == 0);
        return result;
    }
    return result;
}

IntrusivePointer<File> open_file(FilePath const& path) {
    if (path.text.empty()) {
        return {};
    }
    if (path.is_absolute()) {
        if (!System::path_exists(path)) {
            return {};
        }
        return create_normal_file(path, path);
    }
    if (path.protocol_separator() != -1) {
        MutexScope const scope(FileSystemManager::instance().mutex);
        return FileSystemManager::instance().open_file(path);
    }
    FilePath full(application_directory());
    if (!full.append_path(path) || !File::path_exists(full)) {
        return {};
    }
    return create_normal_file(path, full);
}

IntrusivePointer<File> open_normal_file(FilePath const& path) {
    if (path.is_absolute()) {
        return create_normal_file(path, path);
    }
    if (path.protocol_separator() != -1) {
        log_leveled(LogLevel::warning, "%s\n", "Requested normal file contains locator");
        return {};
    }
    FilePath full(application_directory());
    if (!full.append_path(path)) {
        return {};
    }
    return create_normal_file(path, full);
}

FileFindReference find_files(FilePath const& directory, char const* pattern, bool case_insensitive) {
    if (directory.is_absolute() || directory.protocol_separator() == -1) {
        return System::find_files(directory, pattern, case_insensitive);
    }
    MutexScope const scope(FileSystemManager::instance().mutex);
    FileFindReference head;
    for (auto index = static_cast<std::int64_t>(static_cast<std::int32_t>(FileSystemManager::instance().file_systems.size())); index > 0;) {
        --index;
        auto const system = FileSystemManager::instance().file_system_at(static_cast<std::size_t>(index));
        auto found = system->find_files(directory, pattern, case_insensitive);
        if (found.get() == nullptr) {
            continue;
        }
        if (head.get() == nullptr) {
            head = std::move(found);
            continue;
        }
        auto* tail = head.get();
        while (tail->next != nullptr) {
            tail = tail->next.get();
        }
        tail->set_next(found.get());
    }
    std::set<std::pair<FileFindType, std::string>> seen;
    FileFind* previous = nullptr;
    for (auto* entry = head.get(); entry != nullptr;) {
        auto* const following = entry->next.get();
        if (!seen.emplace(entry->type, entry->name).second && previous != nullptr) {
            previous->set_next(following);
        } else {
            previous = entry;
        }
        entry = following;
    }
    return head;
}

FilePath& application_directory() {
    static FilePath directory;
    return directory;
}

FilePath& executable_directory() {
    static FilePath directory;
    return directory;
}

char* set_c_locale() {
    return std::setlocale(LC_ALL, "C");
}

}
