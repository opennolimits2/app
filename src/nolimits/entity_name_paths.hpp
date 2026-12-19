#pragma once

#include <string>
#include <vector>

namespace nolimits {

struct NLCoaster;

std::string escape_entity_name_component(std::string const& text);
void assign_entity_path(std::string& path, std::string const& coaster_name, std::string const& entity_name);
void split_entity_name_components(char const* text, std::vector<std::string>& components);
void unique_track_trigger_name(NLCoaster* coaster, std::string* name);

}
