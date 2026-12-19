#include "nolimits/packages.hpp"

#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/file_system_manager.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/mutex.hpp"
#include "engine/mutex_scope.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser_library.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {

std::vector<UsedPack>& used_packs() {
    static std::vector<UsedPack> packs;
    return packs;
}

namespace {

void record_used_pack(UsedPack const& package) {
    if (std::ranges::any_of(used_packs(), [&](UsedPack const& used) { return used.identifier == package.identifier; })) {
        return;
    }
    auto const& identifier = package.identifier;
    if (identifier != "intern" && identifier != "base" && identifier != "park") {
        engine::log_at_level(engine::LogLevel::notice)("Expansion Pack found: %s (%s)\n", package.name.c_str(), identifier.c_str());
    }
    if (identifier == "base" || identifier == "park") {
        return;
    }
    used_packs().push_back(package);
}

constexpr std::size_t SHORT_INSTALL_HINT_LENGTH = 9;

}

void add_package_alias(std::vector<PackageAlias>& aliases, engine::FilePath const& alias, engine::FilePath const& target) {
    for (auto const& existing : aliases) {
        if (alias.compare_case_insensitive(existing.alias) != 0) {
            continue;
        }
        if (target.compare_case_insensitive(existing.target) == 0) {
            return;
        }
        engine::log_at_level(engine::LogLevel::notice)("Error: similar file alias with two different targets detected\n");
    }
    PackageAlias added;
    added.alias.assign(alias);
    added.target.assign(target);
    aliases.push_back(added);
}

bool parse_package_index(engine::FilePath const& root, engine::File* index_file, UsedPack& package, std::vector<PackageAlias>& aliases,
                         std::vector<PackageLink>& links) {
    std::string downloadable_content_text;
    std::string root_text;
    engine::JobState job_state;
    engine::XMLDocumentScope scope;
    aliases.clear();
    root.get_text(root_text);
    auto error = scope.document.load(index_file);
    if (error != nullptr) {
        job_state.add_load_error(error);
        return false;
    }
    auto const* root_element = scope.document.root.get();
    if (root_element == nullptr || root_element->name != "root") {
        return false;
    }
    auto const* package_element = root_element->find_tag_element("package");
    if (package_element == nullptr) {
        return false;
    }
    if (!package.accepts(*package_element, root_text)) {
        engine::log_at_level(engine::LogLevel::warning)("%s: Package is not accepted\n", root_text.c_str());
        return false;
    }
    if (package.install_hint.size() <= SHORT_INSTALL_HINT_LENGTH) {
        engine::log_at_level(engine::LogLevel::warning)("%s: installation hint from package '%s' is quite short\nThis hint is printed when a park is "
                                              "referencing files from the package and the package is not installed.\nA precise description "
                                              "how to get and install this package is highly recommended.\n",
                                              root_text.c_str(), package.name.c_str());
    }
    package.parse_links(*package_element, root_text, downloadable_content_text, aliases, links);
    return true;
}

void mount_development_data(engine::FilePath const& path) {
    if (path.text.empty()) {
        return;
    }
    if (!engine::File::path_exists(path)) {
        return;
    }
    engine::FileSystemManager::instance().add_normal_file_system("base", path, engine::FilePath());
}

void mount_data_folder(engine::FilePath const& directory, bool mount_unindexed_as_base, bool report_corrupted, bool append) {
    engine::FileSystemManager local(true);
    auto& global = engine::FileSystemManager::instance();
    engine::FilePath index_name("index.xml");
    index_name.normalize();
    std::vector<PackageAlias> aliases;
    std::vector<PackageLink> links;
    UsedPack package;
    local.add_packages("", directory, {"*.nlp", "*.zip", "*.nl2pkg"}, report_corrupted);
    engine::MutexScope const scope(global.mutex);
    auto const count = static_cast<std::int64_t>(static_cast<std::int32_t>(local.file_systems.size()));
    for (std::int64_t position = 0; position != count; ++position) {
        auto const index = append ? position : count - 1 - position;
        auto const system = local.file_system_at(static_cast<std::size_t>(index));
        auto const index_file = system->open(index_name, true);
        if (index_file == nullptr) {
            if (mount_unindexed_as_base) {
                system->set_name("base");
                global.add_file_system(system.get(), append);
            }
            continue;
        }
        if (!parse_package_index(system->root_path(), index_file.get(), package, aliases, links)) {
            continue;
        }
        system->set_name(package.identifier.c_str());
        for (auto const& alias : aliases) {
            system->add_alias(alias.alias, alias.target, true);
        }
        global.add_file_system(system.get(), append);
        record_used_pack(package);
    }
    for (auto const& link : links) {
        if (link.downloadable_content &&!engine::File::path_exists(link.file)) {
            continue;
        }
        auto* library = multi_browser_library_instance.get();
        engine::FilePath group(link.library_entry.c_str());
        library->add_permanent_link(group, link.file, link.synonym, link.tags);
    }
}

}
