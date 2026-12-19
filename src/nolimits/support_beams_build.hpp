#pragma once

#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/beam_profile.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/support_footer.hpp"
#include "nolimits/support_profile_shape.hpp"

#include <cstdint>
#include <vector>

namespace engine {

struct Entity;
struct JobState;

}

namespace nolimits {

struct CoasterStyleSettings;
struct FinalRenderModule;
struct NLCoaster;
struct CoasterIntern;
struct FinalRenderMoveableFromModule;
struct FinalRenderStaticFromModule;
struct PathTable;
struct SupportBeam;
struct SupportBeamNode;
struct Supports;

bool support_beam_precedes(SupportBeam const* first, SupportBeam const* second);

float support_group_distance(std::uint8_t group);
bool roll_mode_is_absolute(SupportFlag* flags);

void create_support_profile_entity(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table, SupportFooterColor const* color,
                                   engine::Vector3<float> const* start, engine::Vector3<float> const* end, bool start_cap, bool end_cap, float size_x,
                                   float size_y, float start_angle, float end_angle, float roll, float accumulated_length, bool lower_flag,
                                   engine::Vector3<float> const* start_axis, bool start_rounded, engine::Vector3<float> const* end_axis,
                                   bool end_rounded, bool absolute_roll, std::uint8_t group, bool is_type_ten, std::uint32_t const* layers,
                                   bool tinted);

void create_support_beam_node_entity(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table, float width,
                                     float height, SupportFooterColor const* color, bool profile_beam, SupportBeam* beam, SupportBeamNode* node,
                                     bool tinted, NLCoaster* coaster);

void build_support_generated_node(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table, SupportBeam* beam,
                                  SupportBeamNode* node, bool tinted, std::uint32_t const* layers, NLCoaster* coaster);

void build_support_module_object(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table,
                                 FinalRenderModule const* module, NLCoaster* coaster);

}
