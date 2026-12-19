#pragma once

#include "engine/gui/gui_initialization.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/pool_block_budget.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/main_menu_controller_input.hpp"
#include "nolimits/main_menu_gestures.hpp"
#include "nolimits/main_menu_pointer_state.hpp"
#include "nolimits/main_menu_slot.hpp"
#include "nolimits/main_menu_teleport_arc.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {

struct JobState;
struct Shader;
struct FilePath;
struct SoundPlayHandle;
struct StereoViewSetup;

}

namespace nolimits {

struct HoverFeedback;
struct Park;
struct NLSceneObject;
struct SceneObjectInstance;
struct NLInteractionObject;
struct MainMenuContent;
struct MenuPointerRays;

enum class HoverState {
    idle,
    hovering,
    pressed,
};

struct MainMenuLayer {
    std::shared_ptr<NLSceneObject> first_shared;
    engine::IntrusivePointer<SceneObjectInstance> first_reference;
    std::shared_ptr<NLSceneObject> second_shared;
    engine::IntrusivePointer<SceneObjectInstance> second_reference;
    std::array<MainMenuSlot, 11> slots;
    std::array<std::array<std::int32_t, 3>, 5> finger_bones;
    std::array<float, 5> finger_curls{};
    engine::Vector3<float> hand_position{};
    std::array<engine::Vector3<float>, 5> finger_tips{};
    engine::Vector3<float> pointer_direction{.x = 0.0f, .y = 0.0f, .z = -1.0f};
    engine::Vector3<float> pointer_right{.x = 1.0f, .y = 0.0f, .z = 0.0f};
    float trigger = 0;
    engine::Vector2<float> stick{};
    NLInteractionObject* hovered_object = nullptr;
    std::uint32_t rumble_milliseconds = 0;
    float rumble_strength = 0;
    HoverState hover_state = HoverState::idle;
    std::uint32_t pending_event = 0;
    engine::Vector3<float> pending_event_vector{};
    engine::Vector3<float> highlight_color{};
    float highlight_intensity = 0;
    std::uint32_t press_milliseconds = 0;
    engine::Vector3<float> press_feedback{};
    bool right_hand = false;
    bool has_watch = false;
    bool first_loaded = false;
    bool second_loaded = false;
    bool input_active = false;
    bool active = false;
    bool selected = false;
    bool first_button = false;
    bool second_button = false;
    bool thumb_down = false;
    bool resting = false;
    bool color_pending = false;

    MainMenuLayer(bool right_hand_flag, bool has_watch_flag);
    MainMenuLayer(MainMenuLayer const&) = delete;
    MainMenuLayer& operator=(MainMenuLayer const&) = delete;
    ~MainMenuLayer();
    bool load(engine::JobState& job, engine::FilePath const& model_path, engine::FilePath const& watch_path, Park* menu_park);
    void reset();
    bool hand_rays(engine::StereoViewSetup const* setup, engine::Vector3<float>* position, engine::Vector3<float>* pointer_direction_out,
                   engine::Vector3<float>* forward) const;
    bool update(float delta, bool pointing_allowed, engine::StereoViewSetup const* setup);
    void update_finger_tips();
    void update_pointer_objects(float delta, engine::Matrix4x3rm<float> const* matrix);
    void pose_thumb(SceneObjectInstance* instance, float curl);
    void pose_index_finger(SceneObjectInstance* instance, float curl);
    void pose_middle_finger(SceneObjectInstance* instance, float curl);
    void pose_ring_finger(SceneObjectInstance* instance, float curl);
    void pose_little_finger(SceneObjectInstance* instance, float curl);
    void update_pointer_hover(NLInteractionObject* candidate, engine::Vector3<float> const* origin);
    void hover_sphere(NLInteractionObject* candidate, engine::Vector3<float> const* origin, HoverFeedback& feedback);
    void hover_box(NLInteractionObject* candidate, engine::Vector3<float> const* origin, HoverFeedback& feedback);
    void store_hover_feedback(HoverFeedback const& feedback);
    void apply_hand_color();

private:
    void hover_pressed(NLInteractionObject* candidate, HoverFeedback& feedback);
    void hover_fading(NLInteractionObject* candidate, HoverFeedback& feedback);
};

struct MainMenuContent {
    MainMenuLayer first_layer{false, true};
    MainMenuLayer second_layer{true, false};
    MainMenuPointerState pointer_state{};
    MainMenuControllerInput controller_input{};
    MainMenuTeleportArc teleport_arc;
    std::shared_ptr<NLSceneObject> loaded_shared;
    engine::IntrusivePointer<SceneObjectInstance> loaded_object;
    std::shared_ptr<NLSceneObject> second_shared;
    std::array<engine::IntrusivePointer<SceneObjectInstance>, 10> objects;
    engine::PoolBlockBudget pool_budget{};
    std::shared_ptr<engine::Shader> third_shared;
    engine::IntrusivePointer<engine::SoundPlayHandle> fourth_object;
    engine::IntrusivePointer<Park> park;
    bool loaded_object_flag = false;
    bool hands_ready = false;
    bool objects_in_scene = false;

    MainMenuContent() = default;
    MainMenuContent(MainMenuContent const&) = delete;
    MainMenuContent& operator=(MainMenuContent const&) = delete;
    ~MainMenuContent();
    void unload();
    void unload_objects();
    void create_pointer_shader(engine::JobState& job);
    void load_target_object(engine::JobState& job);
    void load_park_and_layers(engine::JobState& job);
    void show();
    void update(std::uint32_t time);
    void render_head_mounted_menu(engine::StereoViewSetup const* setup);
    void render(float delta, engine::StereoViewSetup const* setup);
    void apply_teleport_arc(MainMenuTeleportArc const* arc, float yaw);
};

struct MainMenuHolder {
    std::unique_ptr<MainMenuContent> content;

    MainMenuHolder();
    MainMenuHolder(MainMenuHolder const&) = delete;
    MainMenuHolder& operator=(MainMenuHolder const&) = delete;
    ~MainMenuHolder();

    void show();
    void load(engine::JobState& job);
    void apply_menu_pointer_selection(std::array<NLInteractionObject*, 2>* selected, MenuPointerRays* rays);
    void reset_teleport_arc();
    void update(std::uint32_t time);
};

void build_menu_ring(std::array<engine::Vector3<float>, 18>* positions, std::array<engine::Vector3<float>, 18>* normals,
                     engine::Vector3<float> const* direction, std::uint64_t index, std::uint64_t count, engine::Vector3<float> const* points,
                     float radius);

}
