#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/ref_object.hpp"
#include "engine/render_list_node.hpp"
#include "engine/render_object.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/cross_tie_flag.hpp"
#include "nolimits/final_render_model_flags.hpp"
#include "nolimits/model_color_detail.hpp"
#include "nolimits/wear_type.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace engine {
struct MeshBase;
struct Shader;
struct Texture;
}

namespace engine {
struct GameObject;
struct JobState;
struct OccluderMeshList;
struct ViewState;
}

namespace nolimits {
struct CoasterStyleSettings;
struct PathTable;
struct ProfileSweep;
struct RailProfile;
struct TrackLodMesh;
struct Track;
struct TrackStyle;
struct TrackAttachmentCollection;
struct TrackSegmentBuildContext;
struct TrackMeshOutput;
struct TrackAttachmentMatch;
struct TieStepCarry;
struct CreationMeshBuilder;
struct ChainParameters;
struct GameObjectRegistrationTarget;
struct NLCoaster;
struct CoasterIntern;
struct CreationMesh;
struct NLSection;
struct RailConnectorPlacement;
struct SegmentQuad;
struct StationPair;
struct SupportFooterColor;
struct SupportFooterDescription;
struct SupportNodeMainBeam;

enum class TubeFlag;
enum class CatwalkSupportMaterialLevel;
enum class SteelCatwalkSurface;

struct NLFinalRenderElement {
    NLFinalRenderElement();
    virtual ~NLFinalRenderElement();

    engine::RenderListNode render_list_node;
    engine::IntrusivePointer<engine::MeshBase> mesh_reference;
    engine::RenderObjectBufferNodeOwner buffer_nodes;

    void set_mesh_reference(engine::MeshBase* reference);
    void clear_mesh_reference();
    void attach_model(engine::JobState* job, PathTable* table, engine::Model* model, engine::ShaderFlag* flags, std::int32_t level, bool static_object);
    void attach_mesh_with_materials(engine::JobState* job, PathTable* table, engine::MeshBase* mesh, std::int32_t material_count,
                                    engine::RefObject* const* materials, engine::ShaderFlag const* flags, std::int32_t level, bool static_object);
    void build_mesh_batch(engine::MeshBase* mesh, std::shared_ptr<engine::Shader> shader, std::map<std::int32_t, std::int32_t>& vertex_remap,
                          std::vector<std::int32_t>& indices, std::int32_t level);
    void build_chain_element(engine::JobState* context, PathTable* table, NLCoaster* coaster, Track const* track, NLSection const* section,
                             std::uint32_t, ChainParameters const* chain_parameters, bool apply_instancing_flags);
    void build_antiroll_element(engine::JobState* context, PathTable* table, ModelColorDetail detail, NLCoaster* coaster, Track const* track,
                                NLSection const* section, CoasterStyleSettings* settings, double from_distance, double to_distance, bool overridden,
                                ChainParameters const* chain_parameters, std::int32_t simplified, bool apply_instancing_flags);
    void build_base_plate_element(engine::JobState* context, PathTable* table, ModelColorDetail detail, NLCoaster* coaster, Track const* track,
                                  CoasterStyleSettings* settings, std::uint16_t options, double from_distance, double to_distance,
                                  ChainParameters const* chain_parameters, bool apply_instancing_flags);
    void build_level_of_detail_element(engine::JobState* context, PathTable* style, void* extra, std::int32_t type, std::int32_t level_of_detail);
    void build_catwalk_support_element(engine::JobState* job_state, PathTable* table, CatwalkSupportMaterialLevel material_level, bool create_secondary,
                                       SupportFooterColor const* color, engine::Vector3<float> const* start, engine::Vector3<float> const* end,
                                       float start_size, float end_size, float unused_thickness, float start_angle, float end_angle, float unused_roll,
                                       float length, bool start_cap, bool end_cap, engine::Vector3<float> const* start_axis, bool start_rounded,
                                       engine::Vector3<float> const* end_axis, bool end_rounded, bool unused_flag, bool is_type_ten,
                                       std::int32_t level_of_detail_index, std::int32_t attach_level, bool apply_instancing_flags);
    void build_rail_support_connector_element(engine::JobState* context, PathTable* table, NLCoaster* coaster, ModelColorDetail detail,
                                              CoasterStyleSettings* style, RailConnectorPlacement* placement, SupportNodeMainBeam* main_beam,
                                              float sky_light_factor, bool near_detail, bool with_secondary_mesh, bool, std::int32_t simplified,
                                              bool apply_instancing_flags, bool unpainted_metal);
    void build_gate_lod_element(engine::JobState* job_state, PathTable* table, ModelColorDetail detail, CoasterStyleSettings* settings,
                                CreationMesh* mesh, std::int32_t attach_level, bool with_secondary_mesh, bool apply_instancing_flags);
    void build_station_floor_mesh(engine::JobState* job_state, CoasterIntern* intern, PathTable* table, ModelColorDetail detail,
                                  CoasterStyleSettings* settings, NLSection* section, bool variant, StationPair* pair, engine::OccluderMeshList* occluders,
                                  std::int32_t occluder_value, bool occluder_flag);
    void build_support_flange_element(engine::JobState* job_state, GameObjectRegistrationTarget* target, PathTable* table, SupportFooterColor const* color,
                                      bool profile_beam, engine::Matrix4x3rm<float> const* frame, bool position_flag, float width, float height,
                                      float sky_light_factor, bool before_end, bool unused_flag, std::int32_t sides, bool near_detail,
                                      bool create_secondary, std::int32_t attach_level, bool apply_instancing_flags);
    void build_steel_catwalk_element(engine::JobState* job_state, SteelCatwalkSurface surface, PathTable* table, ModelColorDetail detail,
                                     CoasterStyleSettings* settings, std::vector<SegmentQuad>* quads, std::uint32_t first_color, std::uint64_t second_color,
                                     bool reflective, bool sets_mesh_reference, engine::OccluderMeshList* occluder, std::int32_t attach_level,
                                     bool apply_instancing_flags);
    void build_support_footer_element(engine::JobState* context, GameObjectRegistrationTarget* target, PathTable* table,
                                      SupportFooterDescription const* description, engine::Vector3<float> const* position, float rotation, float value);
    void submit_render_list(engine::ViewState const& view) const;
    void render_static(engine::GameObject* object, engine::ViewState const& view) const;
    void render_moveable(engine::GameObject* object, engine::ViewState const& view) const;
};

struct FinalBoxSpine : NLFinalRenderElement {
    void build(void* first_source, void* second_source, Track const* track, std::int32_t ring_mode, TrackSegmentBuildContext const* context,
               BoxSpineSettings const* settings, std::int32_t level, double length, double start_position, double end_position,
               double segment_spacing, double width, double first_extent, double second_extent, double third_extent);
    void sweep_beam_profile(void* first_source, void* second_source, Track const* track, std::int32_t count, std::int32_t step_count,
                            TrackSegmentBuildContext const* context, BoxSpineSettings const* settings, RailProfile& profile, ProfileSweep const& sweep,
                            double track_length, double texture_length, std::int32_t level);
};

struct FinalUniversalBoxSpine : FinalBoxSpine {};

struct RailSweepOutput;

void create_final_render_objects_from_model(engine::JobState* job_state, PathTable* render_style, engine::Model* model,
                                            CoasterStyleSettings* style_settings, FinalRenderModelFlags* flags,
                                            std::shared_ptr<engine::Texture> fallback_texture);

std::unique_ptr<NLFinalRenderElement> create_band_m_box_spine(void* first_source, void* second_source, Track const* track,
                                                  TrackSegmentBuildContext const* context, BoxSpineSettings const* settings,
                                                  std::uint32_t previous_kind, std::int32_t kind, std::uint8_t next_kind, double length,
                                                  double start_position, double end_position, double segment_spacing, std::int32_t level);

std::unique_ptr<NLFinalRenderElement> create_box_spine(void* first_source, void* second_source, Track const* track, std::int32_t ring_mode,
                                           TrackSegmentBuildContext const* context, BoxSpineSettings const* settings, std::int32_t level,
                                           double length, double start_position, double end_position, double segment_spacing, double width,
                                           double first_extent, double second_extent, double third_extent);

std::unique_ptr<NLFinalRenderElement> create_c_beam_box_spine(void* first_source, void* second_source, Track const* track, std::int32_t count,
                                                  std::int32_t step_count, TrackSegmentBuildContext const* context,
                                                  BoxSpineSettings const* settings, bool mirrored, double length, double start_position, double end_position, double texture_length,
                                                  float width, float height, float wall_thickness, float lateral_offset, float vertical_offset,
                                                  std::int32_t level);

std::unique_ptr<NLFinalRenderElement> create_hard_box_spine(void* first_source, void* second_source, Track const* track, std::int32_t count,
                                                std::int32_t step_count, TrackSegmentBuildContext const* context,
                                                HardBoxSpineSettings const* settings, std::int32_t level, double length, double start_position,
                                                double end_position, double texture_length, double profile_length, float width, float height,
                                                float lateral_offset, float vertical_offset, RailSweepOutput* observer);

}
