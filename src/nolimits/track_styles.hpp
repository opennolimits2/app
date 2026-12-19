#pragma once

#include "engine/base_object.hpp"
#include "engine/flags.hpp"
#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/beam_option.hpp"
#include "nolimits/track_style.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
struct Texture;

struct JobState;
}

namespace nolimits {
struct BoltFlangeParameters;
struct ModuleEntry;
struct TrackTriggerListener;
struct CoasterStyleSettings;
struct BrakeSlotBuildInfo;
struct TransportSlotBuildInfo;
struct SlotRequest;
struct PathTable;
struct TrackSegmentBuildContext;
struct SwitchTrackSpecialTrack;
struct EditObjectMatrixStack;
struct Segment;
struct BoxSpineSettings;

enum class XCarLoweredSection {
    previous = 1u << 0,
    next = 1u << 1,
    current = 1u << 2,
};

}

template <>
inline constexpr bool is_flag_enum<nolimits::XCarLoweredSection> = true;

namespace nolimits {

struct MaurerXCarCrossTieUserObj : engine::BaseObject {
    XCarLoweredSection lowered_sections = {};
};

char const* band_m_pattern_texture_resource_class();

struct TrackMeshContext;
struct EditObjectMatrixStack;

enum class TieBoltVariant {
    standard,
    larger,
    largest,
    lowered,
};

struct TrackMeshOutput;

TrackTriggerListener* railroad_tie_object_description();

constexpr auto FIRST_BRAKE_TYPE_NAME = "brakea";
constexpr auto SECOND_BRAKE_TYPE_NAME = "brakeb";
constexpr auto FIRST_TRANSPORT_TYPE_NAME = "transporta";
constexpr auto SECOND_TRANSPORT_TYPE_NAME = "transportb";
constexpr auto FIRST_LAUNCH_TRANSPORT_TYPE_NAME = "transporta1";
constexpr auto SECOND_LAUNCH_TRANSPORT_TYPE_NAME = "transporta2";

}
