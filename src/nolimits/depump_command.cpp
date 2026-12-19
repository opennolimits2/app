#include "nolimits/commands/depump_command.hpp"

#include "engine/lightwave/lightwave_scene.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/depump_target.hpp"
#include "nolimits/park.hpp"

#include <cstdint>

namespace nolimits {

engine::IntrusivePointer<NLCommand> create_depump_command(Park* park, std::int32_t coaster_index, std::int32_t const* depump_parameter) {
    return engine::IntrusivePointer<NLCommand>{new DepumpVerticesCommand(park, coaster_index, depump_parameter)};
}

}
