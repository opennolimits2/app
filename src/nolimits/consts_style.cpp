#include "nolimits/coaster_and_track_style_consts.hpp"

#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"

#include <array>
#include <string>
#include <vector>

namespace nolimits {
namespace {
bool has_type_named(ConstsStyle const& style, std::string const& name) {
    for (auto const& existing : style.types) {
        if (existing.name == name) {
            return true;
        }
    }
    return false;
}
}

bool ConstsStyle::parse_type(engine::JobState& job, engine::XMLTagElement const& type_tag) {
    ConstsType type;
    if (type_tag.name == "brake") {
        type.category = ConstsTypeCategory::brake;
    } else if (type_tag.name == "transport") {
        type.category = ConstsTypeCategory::transport;
    } else {
        job.add_error_formatted("unknown type tag detected: %s", type_tag.name.c_str());
        return false;
    }
    if (!type_tag.get_attribute("name", type.name)) {
        job.add_error("no name in type tag found");
        return false;
    }
    if (type.name.empty()) {
        job.add_error("empty type name found");
        return false;
    }
    if (has_type_named(*this, type.name)) {
        job.add_error_formatted("multiple types with sama name found: %s", type.name.c_str());
        return false;
    }
    auto properties = type_tag.tag_elements();
    while (auto* const property = properties.next()) {
        if (!type.parse_property(job, *property)) {
            return false;
        }
    }
    types.push_back(type);
    return true;
}
}
