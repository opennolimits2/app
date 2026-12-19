#include "engine/localization.hpp"

#include "engine/file.hpp"
#include "engine/file_find.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/properties.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace engine {

void release_localization() {
    localization_properties.reset();
}

std::string const* localized_text(std::string const& key) {
    auto const* const properties = localization_properties.get();
    if (properties == nullptr) {
        return nullptr;
    }
    return properties->find(key);
}

std::string const* localized_text_by_name(char const* key) {
    auto const* const properties = localization_properties.get();
    if (properties == nullptr) {
        return nullptr;
    }
    return properties->find_by_name(key);
}

void load_localization_directory(JobState& job, FilePath const& directory) {
    FilePath path;
    if (directory.text.c_str()[0] == '/' || directory.protocol_separator() != -1) {
        path.assign(directory);
    } else {
        path.assign(application_directory());
        if (!path.append_path(directory)) {
            return;
        }
    }
    auto found = find_files(path, "*.xml", true);
    while (found.get() != nullptr) {
        FilePath found_path;
        found_path.text = found->path;
        auto const file = open_file(found_path);
        if (file != nullptr) {
            Properties properties;
            std::uint32_t const flags = 0;
            if (properties.load_file(job, file.get(), flags)) {
                for (auto const& [key, value] : properties.values) {
                    localization_properties->set_string(key, value);
                }
            }
        }
        found = found->get_next();
    }
}

void load_localization(engine::JobState& job, engine::FilePath const& fallback_directory, engine::FilePath const& language_directory) {
    auto& properties = engine::localization_properties;
    if (properties != nullptr) {
        return;
    }
    properties = std::make_unique<engine::Properties>();
    engine::load_localization_directory(job, fallback_directory);
    if (language_directory.text.empty() || language_directory.text == fallback_directory.text) {
        return;
    }
    engine::load_localization_directory(job, language_directory);
}

}
