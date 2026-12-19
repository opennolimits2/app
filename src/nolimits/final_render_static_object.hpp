#pragma once

#include "engine/entity.hpp"
#include "engine/game_object.hpp"
#include "engine/game_object_message.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_object_create_element_interface.hpp"
#include "nolimits/final_render_rail_connector_element.hpp"
#include "nolimits/final_render_static_game_object.hpp"
#include "nolimits/final_render_static_single_object.hpp"
#include "nolimits/rail_support_connector_creation.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

struct JobState;

}

namespace nolimits {

struct ChainParameters;
struct CoasterStyleSettings;
struct ChainDevice;
struct NLCoaster;
struct PathTable;
struct NLSection;
struct Track;
struct RailConnectorPlacement;
struct SupportNodeMainBeam;

struct FinalRenderChainAndARBBasePlate : FinalRenderStaticSingleObject {};

}
