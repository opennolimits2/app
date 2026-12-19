#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace nolimits {

struct StartupParameters;

struct StartupParameterDefinition {
    enum class ValueForm {
        none,
        separate,
        separate_or_inline,
    };

    enum class Lifetime {
        session,
        once,
        renderer_choice,
    };

    struct Match {
        StartupParameterDefinition const* definition = nullptr;
        char const* value = nullptr;
        std::size_t argument_count = 1;
    };

    std::string_view name;
    std::string_view alias;
    ValueForm value_form = ValueForm::none;
    Lifetime lifetime = Lifetime::session;
    void (*apply)(StartupParameters& parameters, char const* value) = nullptr;

    static Match match(std::vector<std::string> const& arguments, std::size_t index);
};

}
