#include "nolimits/startup_parameters.hpp"

#include "nolimits/startup_parameter_definition.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace nolimits {

StartupParameters& startup_parameters() {
    static StartupParameters parameters;
    return parameters;
}

void StartupParameters::parse(std::vector<std::string> const& arguments) {
    command_line = arguments;
    for (std::size_t index = 1; index < arguments.size();) {
        auto const match = StartupParameterDefinition::match(arguments, index);
        if (match.definition != nullptr) {
            match.definition->apply(*this, match.value);
        }
        index += match.argument_count;
    }
}

std::vector<std::string> StartupParameters::restart_arguments(bool keep_renderer_choice) const {
    using Lifetime = StartupParameterDefinition::Lifetime;
    std::vector<std::string> kept;
    for (std::size_t index = 1; index < command_line.size();) {
        auto const match = StartupParameterDefinition::match(command_line, index);
        auto const lifetime = match.definition != nullptr ? match.definition->lifetime : Lifetime::session;
        if (lifetime == Lifetime::session || (lifetime == Lifetime::renderer_choice && keep_renderer_choice)) {
            kept.insert(kept.end(), command_line.begin() + static_cast<std::ptrdiff_t>(index), command_line.begin() + static_cast<std::ptrdiff_t>(index + match.argument_count));
        }
        index += match.argument_count;
    }
    return kept;
}

}
