#pragma once

#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/no_limits2_coaster_chunk.hpp"
#include "nolimits/no_limits2_custom_track_chunk.hpp"
#include "nolimits/no_limits2_info_chunk.hpp"
#include "nolimits/no_limits2_park_file.hpp"
#include "nolimits/no_limits2_scenery_chunk.hpp"
#include "nolimits/no_limits2_special_track_chunk.hpp"
#include "nolimits/no_limits2_supports_chunk.hpp"
#include "nolimits/no_limits2_terrain_chunk.hpp"
#include "nolimits/park.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/terrain_layer_values.hpp"
#include "nolimits/script_collection.hpp"
#include "nolimits/train_setup.hpp"
#include "nolimits/version_number.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
struct ParkChunkReader {
    Park& park;
    engine::JobState& job;
    engine::File* file;
    NoLimits2ParkFile& park_file;
    bool coasters_only;
    bool from_package;
    VersionNumber const& current_version;
    engine::FilePath directory;
    engine::FilePath file_name;
    VersionNumber info_version;
    engine::JobProgressStep step;
    std::uint32_t coaster_style_replaced = 0;

    ParkChunkReader(Park& reading_park, engine::JobState& reading_job, engine::File* reading_file, NoLimits2ParkFile& reading_park_file,
                    bool first, bool second, VersionNumber const& version);

    void read_info();
    void apply_info(NoLimits2InfoChunk const& info);
    engine::ErrorObjectReference read_coasters();
    engine::ErrorObjectReference read_coaster(std::size_t index, std::size_t count);
    void apply_coaster_settings(NLCoaster& coaster, NoLimits2CoasterChunk& chunk);
    void read_custom_tracks(NLCoaster& coaster, NoLimits2CoasterChunk& chunk, TrackStyle const* style_remap_table);
    void read_custom_track(NLCoaster& coaster, NoLimits2CoasterChunk& chunk, NoLimits2CustomTrackChunk& track_chunk, TrackStyle const* style_remap_table);
    void read_separator_points(CustomTrack& track, NoLimits2CustomTrackChunk& track_chunk, TrackStyle const* style_remap_table);
    void read_support_rail_nodes(CustomTrack& track, NoLimits2CoasterChunk& chunk, NoLimits2CustomTrackChunk& track_chunk);
    engine::ErrorObjectReference read_special_tracks(NLCoaster& coaster, NoLimits2CoasterChunk& chunk, TrackStyle const* style_remap_table);
    engine::ErrorObjectReference read_special_track_connections(NLCoaster& coaster, NLSpecialTrack& special_track,
                                                              NoLimits2SpecialTrackChunk& track_chunk);
    void read_special_track_devices(NLSpecialTrack& special_track, NoLimits2SpecialTrackChunk& track_chunk);
    void read_special_track_branches(NLSpecialTrack& special_track, NoLimits2SpecialTrackChunk& track_chunk, TrackStyle const* style_remap_table);
    void read_trains(NLCoaster& coaster, NoLimits2CoasterChunk& chunk);
    void fill_train_setup(TrainSetup* setup, NoLimits2CoasterChunk& chunk);
    void read_scripts(NLCoaster& coaster, NoLimits2CoasterChunk& chunk, ScriptCollection& scripts);
    void read_supports(NLCoaster& coaster, NoLimits2SupportsChunk& supports_chunk);
    void read_style_options(NLCoaster& coaster, NoLimits2CoasterChunk& chunk, CoasterStyle& style);
    void upgrade_legacy_style_settings(NLCoaster& coaster, CoasterStyle& style);
    void read_terrain();
    void read_terrain_extra_layer_data(NoLimits2TerrainChunk const& chunk, std::int32_t layer_index, TerrainLayerValues& layer);
    void read_terrain_user_layer_data(NoLimits2TerrainChunk const& chunk, std::int32_t layer_index, Terrain& terrain);
    void read_overlays();
    void read_paths();
    engine::ErrorObjectReference read_scenery();
    engine::ErrorObjectReference read_scene_object_instances(NoLimits2SceneryChunk& scenery,
                                                           std::vector<std::shared_ptr<NLSceneObject>> const& scene_objects);
    engine::ErrorObjectReference read_scene_object_instance(NoLimits2SceneryChunk& scenery,
                                                          std::vector<std::shared_ptr<NLSceneObject>> const& scene_objects, std::size_t index,
                                                          std::size_t count);
    void read_instance_script_parameters(NoLimits2SceneryChunk& scenery, SceneObjectInstance& instance, NLSceneObject& scene_object,
                                         std::size_t index);
    void finish_park();

private:
    static std::uint8_t clamped_to_limit(std::uint8_t value, std::uint8_t maximum);
};
}
