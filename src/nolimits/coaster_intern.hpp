#pragma once

#include "engine/entity.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/game_object.hpp"
#include "engine/matrix.hpp"
#include "engine/shader_flag.hpp"
#include "nolimits/dummy_pick_object.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/ref_object_list.hpp"
#include "nolimits/section.hpp"
#include "nolimits/track_handle.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct File;
struct FilePath;
struct GameObject;
struct JobState;
struct Model;
struct ProgMeshObject;
struct SharedResourceKey;
}

namespace nolimits {
struct ProgMeshCreationHandle;
struct BuildingGroup;
struct CoasterStyleSettings;
struct FinalRenderModelFlags;
struct FinalRenderModule;
struct ModuleEntry;
struct ChainDevice;
struct NLCoaster;
struct CoasterStyle;
struct Device;
struct FinalRenderCoasterInternalEntity;
struct FinalRenderSharedResource;
struct Park;
struct PathTable;
struct SceneObjectInstance;
struct NLSection;
struct Segment;
struct NLSpecialTrack;
struct StationGatesDevice;
struct SupportBeam;
struct SupportRailConnector;
struct Supports;
struct Track;
struct TrackStyle;
struct NLTrain;
struct SegmentQuad;
struct SlotBuildBase;
struct SlotRequest;
struct StationPair;
struct TrackAttachmentCollection;
struct TrackAttachmentRecord;
struct TrackSegmentBuildContext;
struct TunnelParameters;
enum class StationLampKind;
enum class SteelCatwalkSurface;

struct CoasterIntern {
    struct SpecialSplinePickObject : DummyPickObject {
        explicit SpecialSplinePickObject(NLCoaster const* coaster);
        ~SpecialSplinePickObject() override;
        bool describe_pick(std::int64_t index, std::string* text, double sample) override;

        std::vector<engine::Vector2<float>> comb_points;
        NLCoaster const* coaster = nullptr;
        std::uint32_t hint_timestamp = 0;
        bool hint_timestamp_reset = true;
    };

    std::vector<engine::IntrusivePointer<engine::Entity>> render_entities;
    NLCoaster* owner_coaster = nullptr;
    std::vector<std::shared_ptr<FinalRenderSharedResource>> shared_objects;
    std::vector<engine::IntrusivePointer<SceneObjectInstance>> scene_object_instances;
    engine::IntrusivePointer<FinalRenderCoasterInternalEntity> retained_chain;
    std::vector<engine::Matrix4x3rm<float>> control_panel_frames;
    RefObjectList bounded_elements;
    std::vector<std::int32_t> carved_tile_indices;
    std::vector<std::int32_t> water_cutout_tile_indices;

    explicit CoasterIntern(NLCoaster* coaster);
    ~CoasterIntern();
    CoasterIntern(CoasterIntern const&) = delete;
    CoasterIntern& operator=(CoasterIntern const&) = delete;
    void link_entity(FinalRenderCoasterInternalEntity* entity);
    void add_scene_object_instance(SceneObjectInstance* instance);
    void add_control_panel_frame(engine::Matrix4x3rm<float> const* frame);
    void clear(engine::JobState* job_state);
    bool detach_terrain(engine::JobState* job_state);
    void attach_terrain(engine::JobState* job_state);
    void rebuild(engine::JobState* job_state);
    void build_tunnels(engine::JobState* job_state, PathTable* table);
    void build_trains(engine::JobState* job_state, PathTable* table);
    void build_buildings(engine::JobState* job_state, PathTable* table);
    void build_track_meshes(engine::JobState* job_state, PathTable* table);
    void build_building_group(engine::JobState* job_state, PathTable* table, BuildingGroup* group);
    void build_section_buildings(engine::JobState* job_state, PathTable* table, NLSection* section, Segment* first_segment,
                                 std::vector<StationPair>* station_pairs);
    void build_train(engine::JobState* job_state, PathTable* table, std::int32_t train_index, NLTrain* train);
    std::shared_ptr<FinalRenderSharedResource> load_final_render_collision_resource(engine::JobState* job_state, engine::File* file,
                                                                                      engine::SharedResourceKey const* key, PathTable* table,
                                                                                      CoasterStyleSettings* settings, engine::ShaderFlag const* shader_flags,
                                                                                      engine::GameObjectFlag const* construction_flags, ModuleEntry* options);
    engine::IntrusivePointer<engine::ProgMeshObject> load_final_render_prog_mesh(engine::JobState* job_state, engine::File* file, engine::SharedResourceKey const* key,
                                                                            PathTable* table, CoasterStyleSettings* settings, engine::ShaderFlag const* shader_flags,
                                                                            engine::GameObjectFlag const* construction_flags, ModuleEntry* options,
                                                                            FinalRenderModelFlags const* flags);
    engine::IntrusivePointer<engine::RefObject> build_model_render_object(engine::JobState* job_state, PathTable* table, engine::FilePath const* path,
                                                                     CoasterStyleSettings const* settings, ModuleEntry* options,
                                                                     FinalRenderModelFlags const* flags);
    void build_device_part_mesh(engine::JobState* job_state, PathTable* table, Track const* track, Device* device, engine::FilePath* path,
                                engine::Matrix4x3rm<float>* frame, CoasterStyleSettings* settings, float scale, bool in_tunnel,
                                std::int32_t cache_variant, ModuleEntry* options);
    void build_chain_mesh(engine::JobState* job_state, PathTable* table, Track const* track, NLSection const* section, ChainDevice* chain);
    void build_antiroll_meshes(engine::JobState* job_state, PathTable* table, Track const* track, NLSection const* section);
    void build_base_plate_meshes(engine::JobState* job_state, PathTable* table, Track const* track, NLSection const* section);
    void build_section_segment_meshes(engine::JobState* job_state, PathTable* table, Track const* track, NLSection const* section,
                                      TrackAttachmentCollection const* collection);
    void build_section_device_meshes(engine::JobState* job_state, PathTable* table, Track const* track, NLSection const* section,
                                     TrackAttachmentCollection const* collection);
    engine::IntrusivePointer<engine::Entity> build_device_part_entity(engine::JobState* job_state, PathTable* table, Park* park, engine::FilePath* path,
                                                              engine::Matrix4x3rm<float>* frame, CoasterStyleSettings* settings, bool in_tunnel,
                                                              float scale, std::int32_t cache_variant, ModuleEntry* options,
                                                              std::vector<engine::IntrusivePointer<engine::GameObject>>* objects);
    void build_special_track_buildings(engine::JobState* job_state, PathTable* table, NLSpecialTrack const* special_track);
    void build_track_section_meshes(engine::JobState* job_state, PathTable* table, Track const* track,
                                    std::vector<TrackAttachmentRecord> const* attachment_records);
    void build_segment_slot_objects(engine::JobState* job_state, PathTable* table, Segment const* segment, TrackSegmentBuildContext* context,
                                    std::vector<TrackAttachmentRecord> const* attachment_records, double piece_length, double piece_start, double piece_end,
                                    double accumulated_length);
    void place_slot_modules(engine::JobState* job_state, PathTable* table, Track const* track, TrackStyle const* style, Segment const* segment,
                            engine::Matrix4x3rm<float> const* frame, CoasterStyleSettings* settings, double distance, Device* device,
                            SlotBuildBase const* lists);
    void build_steel_tunnel_piece(engine::JobState* job_state, PathTable* table, Track const* track, TunnelParameters const* parameters,
                                  CoasterStyleSettings const* settings, std::uint32_t* flags, RefObjectList* list, std::int32_t tunnel_index, TunnelType type,
                                  double piece_length, double start_position, double end_position, double offset_in_run, double run_length);
    void build_wooden_tunnel_piece(engine::JobState* job_state, PathTable* table, Track const* track, TunnelParameters const* parameters,
                                   CoasterStyleSettings const* settings, std::uint32_t* flags, RefObjectList* list, std::int32_t tunnel_index,
                                   TunnelType type, double piece_length, double start_position, double end_position, double offset_in_run, double run_length);
    void build_concrete_tunnel_piece(engine::JobState* job_state, PathTable* table, Track const* track, TunnelParameters const* parameters,
                                     CoasterStyleSettings const* settings, std::uint32_t* flags, RefObjectList* list, std::int32_t tunnel_index,
                                     TunnelType type, double piece_length, double start_position, double end_position, double offset_in_run,
                                     double run_length);
    void build_tunnel_piece(engine::JobState* job_state, PathTable* table, Track const* track, TunnelParameters const* parameters,
                            CoasterStyleSettings const* settings, TunnelType type, std::uint32_t const* flags, RefObjectList* list, std::int32_t tunnel_index,
                            double piece_length, double start_position, double end_position, double offset_in_run, double run_length);
    void build_track_tunnel(engine::JobState* job_state, PathTable* table, Track const* track, std::uint64_t segment_index, std::uint32_t tunnel_index);
    void append_entity(engine::IntrusivePointer<engine::Entity> entity);
    void load_nlpm_prog_mesh(engine::JobState* job_state, PathTable* table, engine::FilePath const* path, engine::SharedResourceKey const* key,
                             CoasterStyleSettings* settings, ModuleEntry* options, FinalRenderModelFlags const* flags,
                             engine::IntrusivePointer<engine::ProgMeshObject>& prog_mesh);
    void load_nlpmx_prog_mesh(engine::JobState* job_state, PathTable* table, engine::FilePath const* path, engine::SharedResourceKey const* key,
                              CoasterStyleSettings* settings, ModuleEntry* options, FinalRenderModelFlags const* flags,
                              engine::IntrusivePointer<engine::ProgMeshObject>& prog_mesh);
    void load_nlpm_device_part(engine::JobState* job_state, PathTable* table, engine::FilePath* path, engine::SharedResourceKey const* key,
                               CoasterStyleSettings* settings, ModuleEntry* options, std::shared_ptr<FinalRenderSharedResource>& resource);
    void load_nlpmx_device_part(engine::JobState* job_state, PathTable* table, engine::FilePath* path, engine::SharedResourceKey const* key,
                                CoasterStyleSettings* settings, ModuleEntry* options, std::shared_ptr<FinalRenderSharedResource>& resource);
    void load_model_device_part(engine::JobState* job_state, PathTable* table, engine::FilePath* path, engine::Matrix4x3rm<float>* frame,
                                engine::SharedResourceKey const* key, CoasterStyleSettings* settings, ModuleEntry* options,
                                std::shared_ptr<FinalRenderSharedResource>& resource);
    void append_render_entity(engine::Entity* entity);
    void build_catwalk_strut_object(engine::JobState* job, engine::Vector3<float> const* offset, engine::Matrix4x3rm<float> const* frame, bool flipped,
                                    CoasterStyleSettings* settings, Track const* track, std::uint32_t color);
    void build_segment_quad_entities(engine::JobState* job_state, SteelCatwalkSurface surface, PathTable* table, Track const* track,
                                     CoasterStyleSettings const* settings, std::vector<SegmentQuad>* quads, std::uint32_t first_color,
                                     std::uint64_t second_color, bool reflective, bool builds_occluder);
    void build_roof_object(engine::JobState* job_state, engine::Vector3<float> const* position);
    void build_roof_support_object(engine::JobState* job_state, Supports* supports, engine::Vector3<float> const* position, StationLampKind kind, float first,
                                   float second);

private:
    static std::uint64_t signed_total(std::int32_t count);
    static void wait_for_prog_mesh_creation(ProgMeshCreationHandle* handle);
    static void mirror_model_along_x(engine::Model* model);
    void build_scene_object_control_panel(engine::JobState* job_state, NLSection* section);
    void build_station_gate_meshes(engine::JobState* job_state, PathTable* table, CoasterStyleSettings* settings, NLSection* section, StationPair* pair,
                                   StationGatesDevice* gates, bool mirrored);
    void load_collision_resource(engine::JobState* job_state, PathTable* table, engine::File* file, engine::SharedResourceKey const* key,
                                 CoasterStyleSettings* settings, ModuleEntry* options, std::shared_ptr<FinalRenderSharedResource>& resource);
    void build_tunnel_model(engine::JobState* job_state, PathTable* table, Track const* track, CoasterStyleSettings const* settings,
                            engine::FilePath const* start_path, engine::FilePath const* middle_path, engine::FilePath const* end_path, double piece_length,
                            double start_position, double end_position, float center_x, float center_y, float width, float height, double offset_in_run,
                            engine::FilePath const* cutout_path, std::uint32_t const* flags, RefObjectList* list, std::int32_t tunnel_index,
                            double run_length, TunnelType type);
    template <typename Info, auto build_slot>
    void build_slot_block(engine::JobState* job_state, PathTable* table, Segment const* segment, Track const* track, TrackStyle* style,
                          CoasterStyle* coaster_style, CoasterStyleSettings* settings, SlotRequest const& request, std::vector<double> const& positions,
                          decltype(Info::shape) info_kind, Device* device);
};
}
