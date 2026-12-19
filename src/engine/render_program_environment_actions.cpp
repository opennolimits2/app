#include "engine/environment_state_request.hpp"
#include "engine/material_shader.hpp"
#include "engine/param_list.hpp"
#include "engine/render_program_parser.hpp"
#include "engine/string_tools.hpp"
#include "engine/universal_render_program.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace engine {
namespace {
constexpr std::uint32_t entity_state = 0xf;
constexpr std::uint32_t entity_parameters_state = 0x15;
constexpr std::uint32_t user_state = 0x3a;
constexpr std::uint32_t user_range_state = 0x3b;
constexpr std::uint32_t last_state = 59;
constexpr std::int32_t UNDEFINED_REGISTER_COUNT = -1;
constexpr std::int32_t LAST_ENTITY_INDEX = 15;
constexpr std::int32_t LAST_USER_INDEX = 31;
constexpr std::size_t ENTITY_PREFIX_LENGTH = 6;
constexpr std::size_t USER_PREFIX_LENGTH = 4;
constexpr std::size_t NUMBER_TEXT_SIZE = 0x100;

struct EnvironmentStateName {
    char const* name = nullptr;
    std::uint32_t state = 0;
    std::int32_t register_count = 0;
    std::size_t parameter_count = 0;
};

constexpr std::array ENVIRONMENT_STATE_NAMES = {
    EnvironmentStateName{.name = "distancefog_params", .state = 0x25, .register_count = 1, },
    EnvironmentStateName{.name = "groundfog_params", .state = 0x26, .register_count = 1, },
    EnvironmentStateName{.name = "groundfog_plane", .state = 0x27, .register_count = 1, },
    EnvironmentStateName{.name = "groundfog_plane_world", .state = 0x28, .register_count = 1, },
    EnvironmentStateName{.name = "light0_worldpos", .state = 0x18, .register_count = 1, },
    EnvironmentStateName{.name = "refractionreflectionmatrixmvp", .state = 0x1, .register_count = 4, },
    EnvironmentStateName{.name = "time", .state = 0x29, .register_count = 1, },
    EnvironmentStateName{.name = "timesintime", .state = 0x2a, .register_count = 1, },
    EnvironmentStateName{.name = "wincoordtoscreentex_param", .state = 0x35, .register_count = 1, },
    EnvironmentStateName{.name = "state.matrix.mvp", .state = 0x17, .register_count = 4, },
    EnvironmentStateName{.name = "state.view.worldpos", .state = 0x37, .register_count = 1, },
    EnvironmentStateName{.name = "state.matrix.eyetoworld3", .state = 0x38, .register_count = 3, },
    EnvironmentStateName{.name = "state.matrix.projection", .state = 0x39, .register_count = 4, },
    EnvironmentStateName{.name = "entityparams", .state = entity_parameters_state, .register_count = UNDEFINED_REGISTER_COUNT, .parameter_count = 2},
};

bool formats_back(char const* format, char const* text, std::int32_t first, std::int32_t second) {
    std::array<char, NUMBER_TEXT_SIZE> formatted{};
    std::snprintf(formatted.data(), formatted.size(), format, first, second);
    return std::strcmp(formatted.data(), text) == 0;
}

void resolve_entity_state(renderprogramparser::EnvironmentStateRequest& request, char const* suffix) {
    std::int32_t index = -1;
    if (std::sscanf(suffix, "%d", &index) != 1 || !formats_back("%d", suffix, index, 0)) {
        return;
    }
    if (static_cast<std::uint32_t>(index) > static_cast<std::uint32_t>(LAST_ENTITY_INDEX)) {
        return;
    }
    request.state = entity_state;
    request.parameters = EntityColorParameters{.color = static_cast<std::uint32_t>(index)};
    request.register_count = 1;
}

}

void renderprogramparser::EnvironmentStateRequest::resolve_user_state(char const* suffix) {
    std::int32_t first = -1;
    std::int32_t second = -1;
    auto const scanned = std::sscanf(suffix, "%d..%d", &first, &second);
    if (scanned == 1) {
        if (!formats_back("%d", suffix, first, 0) || static_cast<std::uint32_t>(first) > static_cast<std::uint32_t>(LAST_USER_INDEX)) {
            return;
        }
        state = user_state;
        parameters = UserParameter{.index = first};
        register_count = 1;
        return;
    }
    if (scanned != 2) {
        failed = true;
        return;
    }
    if (!formats_back("%d..%d", suffix, first, second) || first < 0 || second < first || second > LAST_USER_INDEX) {
        return;
    }
    register_count = second - first + 1;
    if (second == first) {
        state = user_state;
        parameters = UserParameter{.index = first};
        return;
    }
    state = user_range_state;
    parameters = UserParameterRange{.first = first, .count = register_count};
}

void RenderProgramParser::resolve_environment_state(renderprogramparser::EnvironmentStateRequest* request, std::int32_t line,
                                                    char const* name, renderprogramparser::ParamList const* parameters) {
    *request = {};
    std::string text(name);
    to_lower(text);
    auto matched = false;
    for (auto const& entry : ENVIRONMENT_STATE_NAMES) {
        if (text == entry.name) {
            request->state = entry.state;
            request->register_count = entry.register_count;
            request->parameter_count = entry.parameter_count;
            matched = true;
            break;
        }
    }
    if (!matched) {
        if (starts_with(text.c_str(), "entity")) {
            resolve_entity_state(*request, text.c_str() + ENTITY_PREFIX_LENGTH);
        }
        if (request->state == 0 && starts_with(text.c_str(), "user")) {
            request->resolve_user_state(text.c_str() + USER_PREFIX_LENGTH);
        }
    }
    auto const parameter_count = request->parameter_count;
    if (request->failed || request->state == 0) {
        std::string message = "Unknown state string '";
        message.append(name);
        message.push_back('\'');
        record_error(line, message.c_str());
        request->failed = true;
        return;
    }
    if (request->register_count <= 0 && request->register_count != UNDEFINED_REGISTER_COUNT) {
        record_error(line, "Internal error: strange vec count");
        request->failed = true;
        return;
    }
    if (request->state - 1 >= last_state) {
        record_error(line, "Invalid state");
        request->failed = true;
        return;
    }
    auto const supplied = parameters != nullptr ? parameters->values.size() : std::size_t{0};
    if (supplied != parameter_count) {
        lowlevelshader::parser::ParserLocation const location = {.line = line, .source_index = source_index};
        report_error(&location, "EnvParam '%s': Number of params (supplied=%d), does not match with requirement (=%d)", name,
                                                   static_cast<std::int32_t>(supplied), static_cast<std::int32_t>(parameter_count));
        request->failed = true;
        return;
    }
    if (request->state == entity_parameters_state) {
        auto const range = EntityParameterRange{
            .first = static_cast<std::uint32_t>(parameters->values[0]),
            .count = static_cast<std::uint32_t>(parameters->values[1]),
        };
        request->parameters = range;
        if (request->register_count == UNDEFINED_REGISTER_COUNT) {
            request->register_count = static_cast<std::int32_t>(range.count);
        }
    }
    if (request->register_count == UNDEFINED_REGISTER_COUNT) {
        record_error(line, "Internal error: vec count not defined");
        request->failed = true;
    }
}

}
