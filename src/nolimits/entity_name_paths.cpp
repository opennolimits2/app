#include "nolimits/entity_name_paths.hpp"

#include "engine/engine.hpp"
#include "nolimits/coaster.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr char SEPARATOR = '/';
constexpr char ESCAPE = '\\';
}

std::string escape_entity_name_component(std::string const& text) {
    std::string result;
    result.reserve(text.size());
    for (auto const character : text) {
        if (character == ESCAPE) {
            result.append("\\\\");
            continue;
        }
        if (character == SEPARATOR) {
            result.append("\\/");
            continue;
        }
        result.push_back(character);
    }
    return result;
}

void assign_entity_path(std::string& path, std::string const& coaster_name, std::string const& entity_name) {
    path = escape_entity_name_component(coaster_name);
    path.push_back(SEPARATOR);
    path.append(escape_entity_name_component(entity_name));
}

void split_entity_name_components(char const* text, std::vector<std::string>& components) {
    std::string component;
    components.clear();
    auto escaped = false;
    for (; *text != 0; ++text) {
        if (escaped) {
            component.push_back(*text);
            escaped = false;
            continue;
        }
        if (*text == ESCAPE) {
            escaped = true;
            continue;
        }
        if (*text == SEPARATOR) {
            components.push_back(component);
            component.clear();
            continue;
        }
        component.push_back(*text);
    }
    components.push_back(component);
}

void unique_track_trigger_name(NLCoaster* coaster, std::string* name) {
    std::string path;
    std::int32_t number = 1;
    do {
        auto candidate = std::to_string(number);
        candidate.insert(0, "Trigger");
        *name = std::move(candidate);
        coaster->name(&path);
        path.append("/trigger/");
        path.append(escape_entity_name_component(*name));
        ++number;
    } while (engine::entity_id_for_name(path) != 0);
}
}
