#pragma once

#include "engine/entity.hpp"
#include "engine/file_path.hpp"
#include "engine/flags.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/station_platform_part.hpp"
#include "nolimits/station_seat_locker_part.hpp"
#include "nolimits/track_attachment.hpp"
#include "nolimits/track_slot_build.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

struct GameObject;
struct Model;
struct JobState;

}

namespace nolimits {

struct CatwalkParameters;
struct ChainParameters;
struct ChainDevice;
struct NLCoaster;
struct CoasterIntern;
struct Device;
struct Park;
struct PathTable;
struct NLSection;
struct Segment;
struct Track;

void resolve_model_file_path(engine::FilePath* path, bool include_nlpm_variants);
enum class SegmentMeshOption {
    left_catwalk = 1u << 0,
    right_catwalk = 1u << 1,
    transparent = 1u << 2,
    left_rail_lights = 1u << 3,
    right_rail_lights = 1u << 4,
};

}

template <>
inline constexpr bool is_flag_enum<nolimits::SegmentMeshOption> = true;

namespace nolimits {

void build_segment_mesh(engine::JobState* job_state, CoasterIntern* intern, PathTable* table, Track const* track,
                        SegmentMeshOption const* options, CatwalkParameters const* catwalk, CoasterStyleSettings* settings, Segment* segment,
                        double length, double start_distance, double end_distance, std::array<std::uint32_t, 2> const* rail_lights_colors,
                        TrackAttachmentCollection const* collection);
engine::IntrusivePointer<engine::Entity> build_chain_entity(engine::JobState* job_state, PathTable* table, NLCoaster* coaster, Track const* track,
                                                    NLSection const* section, ChainDevice* chain, WearType wear_type,
                                                    ChainParameters const* chain_parameters);
engine::IntrusivePointer<engine::Entity> build_antiroll_entity(engine::JobState* job_state, PathTable* table, NLCoaster* coaster, Track const* track,
                                                       NLSection const* section, CoasterStyleSettings* settings, bool overridden,
                                                       ChainParameters const* chain_parameters, double from_distance, double to_distance);
engine::IntrusivePointer<engine::Entity> build_base_plate_entity(engine::JobState* job_state, PathTable* table, NLCoaster* coaster,
                                                         Track const* track, CoasterStyleSettings* settings, bool overridden,
                                                         ChainParameters const* chain_parameters, double from_distance, double to_distance);

}
