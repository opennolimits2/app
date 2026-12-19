#include "engine/collada/document.hpp"

#include "engine/collada/animation_channel.hpp"
#include "engine/collada/animation_conversion.hpp"
#include "engine/collada/matrix_animation_channel.hpp"
#include "engine/collada/matrix_component_animation_channel.hpp"
#include "engine/collada/rotation_animation_channel.hpp"
#include "engine/collada/scale_animation_channel.hpp"
#include "engine/collada/scale_xyz_animation_channel.hpp"
#include "engine/collada/scene_conversion.hpp"
#include "engine/collada/translation_animation_channel.hpp"
#include "engine/collada/translation_xyz_animation_channel.hpp"
#include "engine/string_tools.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::collada {
namespace {
struct ComponentSuffix {
    char const* pattern;
    char const* component;
    std::size_t length;
};

constexpr std::array COMPONENT_SUFFIXES = {
    ComponentSuffix{".X", "X", 2},         ComponentSuffix{".Y", "Y", 2},         ComponentSuffix{".Z", "Z", 2},
    ComponentSuffix{".ANGLE", "ANGLE", 6}, ComponentSuffix{"(0)(0)", "(0)(0)", 6}, ComponentSuffix{"(1)(0)", "(1)(0)", 6},
    ComponentSuffix{"(2)(0)", "(2)(0)", 6}, ComponentSuffix{"(3)(0)", "(3)(0)", 6}, ComponentSuffix{"(0)(1)", "(0)(1)", 6},
    ComponentSuffix{"(1)(1)", "(1)(1)", 6}, ComponentSuffix{"(2)(1)", "(2)(1)", 6}, ComponentSuffix{"(3)(1)", "(3)(1)", 6},
    ComponentSuffix{"(0)(2)", "(0)(2)", 6}, ComponentSuffix{"(1)(2)", "(1)(2)", 6}, ComponentSuffix{"(2)(2)", "(2)(2)", 6},
    ComponentSuffix{"(3)(2)", "(3)(2)", 6}, ComponentSuffix{"(0)(3)", "(0)(3)", 6}, ComponentSuffix{"(1)(3)", "(1)(3)", 6},
    ComponentSuffix{"(2)(3)", "(2)(3)", 6}, ComponentSuffix{"(3)(3)", "(3)(3)", 6},
};

constexpr std::array MATRIX_COMPONENT_PATTERNS = {
    "(0)(0)", "(1)(0)", "(2)(0)", "(3)(0)", "(0)(1)", "(1)(1)", "(2)(1)", "(3)(1)",
    "(0)(2)", "(1)(2)", "(2)(2)", "(3)(2)", "(0)(3)", "(1)(3)", "(2)(3)", "(3)(3)",
};

constexpr std::uint32_t last_transform_type = 3;

bool is_matrix_component(std::string const& suffix) {
    for (auto const* pattern : MATRIX_COMPONENT_PATTERNS) {
        if (string_equals(suffix, pattern)) {
            return true;
        }
    }
    return false;
}

bool is_axis(std::string const& suffix) {
    return string_equals(suffix, "X") || string_equals(suffix, "Y") || string_equals(suffix, "Z");
}

bool is_reference(std::string const& text) {
    return text.size() > 1 && text[0] == '#';
}
}

void Animation::convert_channel(NodeAnimationMap* map, std::unique_ptr<Input> const* inputs_begin,
                                std::unique_ptr<Input> const* inputs_end, std::string const* node_id, std::string const* component) const {
    auto entry = map->begin();
    for (; entry != map->end(); ++entry) {
        if (entry->first->id == *node_id) {
            break;
        }
    }
    if (entry == map->end()) {
        return;
    }
    Input const* times_input = nullptr;
    Input const* values_input = nullptr;
    for (auto input = inputs_begin; input != inputs_end; ++input) {
        if (times_input == nullptr && (*input)->semantic == "INPUT") {
            times_input = input->get();
            continue;
        }
        if (values_input == nullptr) {
            values_input = (*input)->semantic == "OUTPUT" ? input->get() : nullptr;
        }
    }
    std::string suffix;
    std::string transform_sid;
    auto matched = false;
    for (auto const& candidate : COMPONENT_SUFFIXES) {
        if (!ends_with(*component, candidate.pattern)) {
            continue;
        }
        suffix.assign(candidate.component);
        transform_sid = std::string(*component, 0, component->size() - candidate.length);
        matched = true;
        break;
    }
    if (!matched) {
        transform_sid = *component;
    }
    Transform const* transform = nullptr;
    for (auto const& candidate : entry->first->transforms) {
        if (candidate->sid == transform_sid) {
            transform = candidate.get();
            break;
        }
    }
    if (transform == nullptr || times_input == nullptr || values_input == nullptr) {
        return;
    }
    if (!is_reference(times_input->source) || !is_reference(values_input->source)) {
        return;
    }
    auto const* const sources_begin = sources.data();
    auto const* const sources_end = sources_begin + sources.size();
    auto const* const times_source = find_source(sources_begin, sources_end, times_input->source.c_str() + 1);
    auto const* const values_source = find_source(sources_begin, sources_end, values_input->source.c_str() + 1);
    if (times_source == nullptr || values_source == nullptr) {
        return;
    }
    std::vector<double> times;
    if (!read_source_times(times_source, times)) {
        return;
    }
    if (times.empty()) {
        return;
    }
    auto& targets = entry->second;
    auto const type = static_cast<std::uint32_t>(transform->type);
    if (type > last_transform_type) {
        return;
    }
    switch (transform->type) {
    case TransformType::matrix: {
        if (suffix.empty()) {
            std::vector<Matrix4x4<double>> matrices;
            if (!values_source->read_matrices(matrices)) {
                return;
            }
            if (times.size() != matrices.size()) {
                return;
            }
            targets.channels.push_back(std::make_unique<MatrixAnimationChannel>(&transform_sid, &times, &matrices));
            return;
        }
        if (!is_matrix_component(suffix)) {
            return;
        }
        auto const row = static_cast<std::int32_t>(static_cast<std::int8_t>(suffix[1])) - '0';
        auto const column = static_cast<std::int32_t>(static_cast<std::int8_t>(suffix[4])) - '0';
        std::vector<double> values;
        std::string parameter_name;
        if (!values_source->read_column(0, values, parameter_name)) {
            return;
        }
        if (times.size() != values.size()) {
            return;
        }
        targets.channels.push_back(std::make_unique<MatrixComponentAnimationChannel>(&transform_sid, row, column, &times, &values));
        return;
    }
    case TransformType::translate:
    case TransformType::scale: {
        auto const is_translate = transform->type == TransformType::translate;
        if (suffix.empty()) {
            std::vector<double> x;
            std::vector<double> y;
            std::vector<double> z;
            std::string parameter_name;
            if (!values_source->read_column(0, x, parameter_name)) {
                return;
            }
            if (!values_source->read_column(1, y, parameter_name)) {
                return;
            }
            if (!values_source->read_column(2, z, parameter_name)) {
                return;
            }
            if (times.size() != x.size() || times.size() != y.size() || times.size() != z.size()) {
                return;
            }
            if (is_translate) {
                targets.channels.push_back(std::make_unique<TranslationXYZAnimationChannel>(&transform_sid, &times, &x, &y, &z));
            } else {
                targets.channels.push_back(std::make_unique<ScaleXYZAnimationChannel>(&transform_sid, &times, &x, &y, &z));
            }
            return;
        }
        if (!is_axis(suffix)) {
            return;
        }
        std::vector<double> values;
        std::string parameter_name;
        if (!values_source->read_column(0, values, parameter_name)) {
            return;
        }
        auto const axis = static_cast<std::uint32_t>(static_cast<std::int8_t>(suffix[0]) - 'X');
        if (axis > 2) {
            return;
        }
        if (times.size() != values.size()) {
            return;
        }
        if (is_translate) {
            targets.channels.push_back(
                std::make_unique<TranslationAnimationChannel>(&transform_sid, static_cast<std::int32_t>(axis), &times, &values));
        } else {
            targets.channels.push_back(
                std::make_unique<ScaleAnimationChannel>(&transform_sid, static_cast<std::int32_t>(axis), &times, &values));
        }
        return;
    }
    case TransformType::rotate: {
        if (suffix.empty()) {
            return;
        }
        if (!is_axis(suffix) && !string_equals(suffix, "ANGLE")) {
            return;
        }
        std::vector<double> values;
        std::string parameter_name;
        if (!values_source->read_column(0, values, parameter_name)) {
            return;
        }
        std::int32_t component_index = 0;
        if (string_equals(suffix, "X")) {
            component_index = 0;
        } else if (string_equals(suffix, "Y")) {
            component_index = 1;
        } else if (string_equals(suffix, "Z")) {
            component_index = 2;
        } else if (string_equals(suffix, "ANGLE")) {
            component_index = 3;
        } else {
            return;
        }
        if (times.size() != values.size()) {
            return;
        }
        targets.channels.push_back(std::make_unique<RotationAnimationChannel>(&transform_sid, component_index, &times, &values));
        return;
    }
    default:
        return;
    }
}

void Animation::convert(NodeAnimationMap* map) const {
    for (auto const& channel_reference : channels) {
        auto const* const channel = channel_reference.get();
        if (channel->target.size() < 3) {
            continue;
        }
        if (!is_reference(channel->source)) {
            continue;
        }
        auto const separator = channel->target.find('/', 0);
        if (separator == 0) {
            continue;
        }
        if (separator >= channel->target.size()) {
            continue;
        }
        std::string const node_id(channel->target, 0, separator);
        std::string const component(channel->target, separator + 1, std::string::npos);
        if (component.empty()) {
            continue;
        }
        if (component.find('/', 0) != std::string::npos) {
            continue;
        }
        auto const* const sampler_identifier = channel->source.c_str() + 1;
        for (auto const& sampler : samplers) {
            if (sampler->id == sampler_identifier) {
                auto const* const inputs_begin = sampler->inputs.data();
                convert_channel(map, inputs_begin, inputs_begin + sampler->inputs.size(), &node_id, &component);
                break;
            }
        }
    }
    for (auto const& child : animations) {
        child->convert(map);
    }
}
}
