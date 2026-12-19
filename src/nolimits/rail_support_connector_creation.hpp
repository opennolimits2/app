#pragma once

#include "engine/entity.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine {

struct JobState;

}

namespace nolimits {

struct CoasterStyleSettings;
struct NLCoaster;
struct PathTable;
struct RailConnectorPlacement;
struct SupportNodeMainBeam;

engine::IntrusivePointer<engine::Entity> create_rail_support_connector(engine::JobState* job_state, PathTable* table, NLCoaster* coaster,
                                                               CoasterStyleSettings* style, RailConnectorPlacement* placement,
                                                               SupportNodeMainBeam* main_beam, std::uint32_t const* flags, bool has_sky_light_factor,
                                                               bool unpainted_metal, float sky_light_factor);

}
