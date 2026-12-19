#pragma once

#include "engine/properties.hpp"

#include <memory>
#include <string>

namespace engine {

struct FilePath;
struct JobState;

std::string const* localized_text(std::string const& key);
std::string const* localized_text_by_name(char const* key);
inline std::unique_ptr<Properties> localization_properties;
void load_localization_directory(JobState& job, FilePath const& directory);
void load_localization(JobState& job, FilePath const& fallback_directory, FilePath const& language_directory);
void release_localization();

}
