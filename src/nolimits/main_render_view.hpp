#pragma once

#include "engine/matrix.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct DynamicDraw;
struct Frustum;
struct StereoViewSetup;
struct ViewState;
}

namespace nolimits {
struct EngineOwnedInstance;
struct EngineOwnedPart;
struct EngineOwnedInstanceElement;
struct MainMenuHolder;
struct MessageQueue;
struct Main;
struct Paths;
struct Park;
struct ParkLoadedListener;
struct ParticleLighting;

enum class OcclusionCullingMode {
    off,
    with_occluders,
    without_occluders,
};

OcclusionCullingMode& software_occlusion_culling_mode();
void* draw_tree_edit_objects();
bool occluder_overlay_enabled();
void update_first_message_list(MessageQueue* messages);
bool& edit_objects_rendered();
void render_engine_owned_object(std::vector<std::weak_ptr<void>> const& entries, ParticleLighting* helper, engine::ViewState* view_state);
void render_engine_owned_instance(EngineOwnedInstance* instance, ParticleLighting* helper, engine::ViewState* view_state,
                                  engine::Matrix4x3rm<float> const* orientation);
void render_engine_owned_part(EngineOwnedPart* part, EngineOwnedInstanceElement* element, void* unused, engine::ViewState* view_state,
                              engine::Matrix4x3rm<float> const* orientation);
void render_head_mounted_menu(MainMenuHolder* menu, engine::StereoViewSetup const* setup);
}
