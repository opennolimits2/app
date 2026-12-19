#pragma once

#include "engine/tick_entity_data.hpp"
#include "engine/vector.hpp"
#include "nolimits/final_render_coaster_internal_entity.hpp"
#include "nolimits/railing_light_handler_entity.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

struct JobState;

}

namespace nolimits {

struct CoasterIntern;
struct SceneObjectInstance;
struct Supports;

enum class StationLampKind {
    light_and_effect,
    effect_only,
    light_only,
    light_only_with_shadows,
};

}
