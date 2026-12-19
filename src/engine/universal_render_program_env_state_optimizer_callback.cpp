#include "engine/universal_render_program_env_state_optimizer_callback.hpp"

#include "engine/environment_parameters.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
void UniversalRenderProgramEnvStateOptimizerCallback::optimize(std::vector<EnvironmentState>* states) const {
    for (auto remaining = states->size(); remaining != 0; --remaining) {
        auto const index = remaining - 1;
        if (!keeps(&(*states)[index])) {
            states->erase(states->begin() + static_cast<std::ptrdiff_t>(index));
        }
    }
    auto restart = true;
    while (restart) {
        restart = false;
        auto const count = states->size();
        if (count < 2) {
            return;
        }
        auto const last_index = count - 1;
        auto more = true;
        for (std::size_t index = 0; index != last_index && !restart; ++index) {
            auto& current = (*states)[index];
            std::int32_t first = 0;
            std::int32_t end = 0;
            if (current.state == RANGED_ENVIRONMENT_STATE) {
                auto const range = parameters_or_default<UserParameterRange>(current.parameters);
                first = range.first;
                end = range.count + first;
            } else if (current.state == SINGLE_ENVIRONMENT_STATE) {
                first = parameters_or_default<UserParameter>(current.parameters).index;
                end = first + 1;
            } else {
                more = index + 1 < last_index;
                continue;
            }
            if (first == -1 || index + 1 >= count) {
                more = index + 1 < last_index;
                continue;
            }
            auto const parameter = current.parameter_index;
            auto const span = end - first;
            auto const end_parameter = parameter + span;
            for (auto other_index = index + 1; other_index != count; ++other_index) {
                auto const& other = (*states)[other_index];
                std::int32_t other_first = 0;
                std::int32_t other_end = 0;
                if (other.state == RANGED_ENVIRONMENT_STATE) {
                    auto const range = parameters_or_default<UserParameterRange>(other.parameters);
                    other_first = range.first;
                    other_end = range.count + other_first;
                } else if (other.state == SINGLE_ENVIRONMENT_STATE) {
                    other_first = parameters_or_default<UserParameter>(other.parameters).index;
                    other_end = other_first + 1;
                } else {
                    continue;
                }
                if (other_first == -1) {
                    continue;
                }
                auto const other_parameter = other.parameter_index;
                auto const other_span = other_end - other_first;
                auto const merged_count = other_span + span;
                if (other_end == first && other_parameter + other_span == parameter) {
                    if (!merges(&other, &current)) {
                        continue;
                    }
                    current.state = RANGED_ENVIRONMENT_STATE;
                    current.parameter_index = other_parameter;
                    current.count = merged_count;
                    current.parameters = UserParameterRange{.first = other_first, .count = merged_count};
                } else if (end == other_first && end_parameter == other_parameter) {
                    if (!merges(&current, &other)) {
                        continue;
                    }
                    current.state = RANGED_ENVIRONMENT_STATE;
                    current.parameter_index = parameter;
                    current.count = merged_count;
                    current.parameters = UserParameterRange{.first = first, .count = merged_count};
                } else {
                    continue;
                }
                states->erase(states->begin() + static_cast<std::ptrdiff_t>(other_index));
                if (!more) {
                    return;
                }
                restart = true;
                break;
            }
            more = index + 1 < last_index;
        }
    }
}
}
