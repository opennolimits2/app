#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"

#include <vector>

namespace nolimits {

void assign_script_parameters(std::vector<ScriptParameter>& destination, ScriptParameter const* first, ScriptParameter const* last) {
    destination.assign(first, last);
}

}
