#pragma once

#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_commands.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_destruction.hpp"
#include "nolimits/no_limits2_coaster_chunk.hpp"
#include "nolimits/no_limits2_custom_track_chunk.hpp"
#include "nolimits/no_limits2_info_chunk.hpp"
#include "nolimits/no_limits2_park_file.hpp"
#include "nolimits/no_limits2_scenery_chunk.hpp"
#include "nolimits/no_limits2_special_track_chunk.hpp"
#include "nolimits/no_limits2_supports_chunk.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/script_collection.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/script_parameter_value.hpp"
#include "nolimits/script_settings.hpp"
#include "nolimits/train_setup.hpp"
#include "nolimits/version_number.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
struct BaseTrack;
struct CoasterStyle;
struct Park;
struct NLSceneObject;
struct SceneObjectInstance;
struct NLPickMemento;
struct TrackStyle;
struct Terrain;
struct PathData;
struct Paths;
struct TerrainLayerValues;
struct RollPoint;
struct SupportBeam;
struct SupportFooterNode;
struct SupportFreeNode;

struct PrefabNodeData {
    double size = 1.0;
    engine::FilePath path;
    std::uint32_t kind = 0;
};

bool script_parameter_values_differ(ScriptParameterValue const* first, ScriptParameterValue const* second);

std::uint8_t& legacy_park_first_threshold();
inline std::uint8_t legacy_park_second_threshold = 0;

std::uint32_t support_prefab_properties(SupportFlag const* index);

}
