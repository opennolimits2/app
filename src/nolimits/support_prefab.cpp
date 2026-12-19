#include "nolimits/support_prefab.hpp"

#include "engine/file.hpp"
#include "engine/job_state.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/park.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_template_or_prefab.hpp"
#include "nolimits/support_template_parameter.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/supports_place_prefab.hpp"
#include "nolimits/track_style.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
namespace {
constexpr std::int32_t MAXIMUM_PARAMETER_COUNT = 8;
}

bool SupportPrefab::load(engine::JobState& job_state, engine::FilePath const& path) {
    engine::FilePath resolved;
    description.clear();
    preview.clear();
    classpath.clear();
    class_name.clear();
    parameter_count = 0;
    type = SupportTemplateType::none;
    auto const file = job_state.open_file(path, false);
    if (file == nullptr) {
        return false;
    }
    resolved.assign(file->path());
    engine::XMLDocumentScope scope;
    auto const error = scope.document.load(file.get());
    if (error != nullptr) {
        job_state.add_load_error(error);
        return false;
    }
    auto* const root = scope.document.root.get();
    if (root == nullptr || root->name != "root") {
        job_state.add_path_error_formatted(resolved, "no <root> tag found");
        return false;
    }
    auto* const prefab_tag = root->find_tag_element("prefab");
    if (prefab_tag == nullptr) {
        job_state.add_path_error_formatted(resolved, "no <prefab> tag found");
        return false;
    }
    return parse(job_state, prefab_tag, resolved);
}

bool SupportPrefab::parse(engine::JobState& job_state, engine::XMLTagElement* tag, engine::FilePath const& path) {
    std::string text;
    std::string path_text;
    engine::FilePath preview_path;
    engine::FilePath directory;
    path.get_directory(directory);
    path.get_text(path_text);
    description.clear();
    preview.clear();
    classpath.clear();
    class_name.clear();
    parameter_count = 0;
    type = SupportTemplateType::none;
    engine::XMLTagIterator parameter_tags;
    engine::XMLTagIterator enum_tags;
    if (auto* const description_tag = tag->find_tag_element("description")) {
        text.clear();
        description_tag->get_text(text);
        description = text;
    }
    if (auto* const preview_tag = tag->find_tag_element("preview")) {
        if (preview_tag->get_text(text)) {
            preview_path.set_text(text.c_str());
            directory.resolve_relative(preview_path, preview);
        }
    }
    auto prefab_type_valid = false;
    if (auto* const prefab_type_tag = tag->find_tag_element("prefabtype")) {
        if (prefab_type_tag->get_text(text)) {
            if (text == "railconnector") {
                type = SupportTemplateType::rail_connector;
                prefab_type_valid = true;
            } else if (text == "footer") {
                type = SupportTemplateType::footer;
                prefab_type_valid = true;
            } else if (text == "free") {
                type = SupportTemplateType::free_node;
                prefab_type_valid = true;
            }
        }
    }
    parameter_tags = tag->tag_elements("parameter");
    while (auto* const parameter_tag = parameter_tags.next()) {
        if (parameter_count == MAXIMUM_PARAMETER_COUNT) {
            job_state.add_error_formatted("Too many parameters in prefab.");
            break;
        }
        auto& parameter = parameters[parameter_count];
        parameter.label.clear();
        parameter.default_value = 0;
        parameter.type = SupportParameterType::boolean;
        parameter.unit = SupportParameterUnit::none;
        parameter.minimum = 0;
        parameter.maximum = 0;
        parameter.enum_values.clear();
        auto valid = false;
        auto label_tags = parameter_tag->tag_elements("label");
        if (auto* const label_tag = label_tags.next()) {
            text.clear();
            if (label_tag->get_text(text)) {
                parameter.label = text;
                valid = true;
            } else {
                job_state.add_error_formatted("Empty parameter label in prefab.");
            }
        } else {
            job_state.add_error_formatted("No parameter label in prefab.");
        }
        auto unit_tags = parameter_tag->tag_elements("unit");
        if (auto* const unit_tag = unit_tags.next()) {
            text.clear();
            if (!unit_tag->get_text(text)) {
                job_state.add_error_formatted("Empty parameter unit in prefab.");
                valid = false;
            } else if (text == "one") {
                parameter.unit = SupportParameterUnit::none;
            } else if (text == "distance") {
                parameter.unit = SupportParameterUnit::distance;
            } else {
                job_state.add_error_formatted("Unknown parameter unit in prefab.");
                valid = false;
            }
        }
        valid = parameter.parse_type(job_state, *parameter_tag, text, enum_tags, valid);
        parameter_tag->get_tag_double("default", parameter.default_value);
        parameter_tag->get_tag_double("min", parameter.minimum);
        parameter_tag->get_tag_double("max", parameter.maximum);
        if (!valid) {
            continue;
        }
        if (parameter.is_valid(job_state)) {
            parameter_count = parameter_count + 1;
        }
    }
    if (!prefab_type_valid) {
        job_state.add_error_formatted("None, empty or invalid <prefabtype> tag in prefab.");
    }
    if (auto* const classpath_tag = tag->find_tag_element("classpath")) {
        if (classpath.text.empty()) {
            if (classpath_tag->get_text(text)) {
                preview_path.set_text(text.c_str());
                directory.resolve_relative(preview_path, classpath);
            } else {
                classpath.clear();
            }
        }
    }
    if (auto* const class_tag = tag->find_tag_element("class")) {
        if (class_name.empty()) {
            text.clear();
            class_tag->get_text(text);
            class_name = text;
        }
    }
    if (!prefab_type_valid) {
        return false;
    }
    if (classpath.text.empty()) {
        classpath.assign(directory);
        if (classpath.text.empty()) {
            job_state.add_error_formatted("None or empty <classpath> tag found in prefab, classpath cannot be detected automatically.");
        }
    }
    auto result = !classpath.text.empty();
    if (class_name.empty()) {
        job_state.add_error_formatted("%s: None or empty <class> tag in prefab.", path_text.c_str());
        result = false;
    }
    return result;
}

namespace {
std::int32_t truncated_variant(double value) {
    auto const rounding = value < 0 ? -0.4999999999999998 : 0.5;
    auto const shifted = value + rounding;
    if (shifted != shifted) {
        return 0;
    }
    if (shifted >= 2147483648.0) {
        return INT32_MAX;
    }
    if (shifted <= -2147483649.0) {
        return INT32_MIN;
    }
    return static_cast<std::int32_t>(shifted);
}
}

std::int32_t SupportPrefab::variant_index(SupportRailConnector const& connector, std::int32_t slot) const {
    if (parameter_count <= slot) {
        return 0;
    }
    auto const& parameter = parameters[static_cast<std::size_t>(slot)];
    if (parameter.type != SupportParameterType::enumeration) {
        return 0;
    }
    auto const index = truncated_variant(connector.parameters[static_cast<std::size_t>(slot)]);
    if (index < 0) {
        return 0;
    }
    if (static_cast<std::uint64_t>(index) >= parameter.enum_values.size()) {
        return 0;
    }
    return index;
}
}
