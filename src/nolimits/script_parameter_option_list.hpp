#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "nolimits/script_collection.hpp"
#include "nolimits/script_parameter_dialog.hpp"

#include <vector>

namespace nolimits {
struct ScriptParameterOptionList {
    std::vector<ScriptParameterOption> options;
    std::vector<ScriptParameterOptionAlias> aliases;

    template <typename Value>
    void exchange_option(engine::gui::DataExchange* exchange, char const* name, Value& value) const;
};
}
