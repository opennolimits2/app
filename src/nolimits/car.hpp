#pragma once

#include "nolimits/averager.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/bts_spike_vertical_coaster_style.hpp"
#include "nolimits/flyer_car_parameters.hpp"
#include "engine/entity_message_delegate_interface.hpp"
#include "engine/file_path.hpp"
#include "engine/flags.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "nolimits/sound_reference.hpp"
#include "nolimits/spin_model.hpp"
#include "nolimits/swing_model.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/track_range.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

struct GameObject;

}

namespace nolimits {

struct NLTrain;
struct RollThing;
struct BTSSpikeVerticalCoasterStyle;
struct Gear;
struct ASteeringGear;
struct Car;
struct BackBalancedCar;
struct FrontBalancedCar;

enum class RollThingChange {
    placement = 1u << 0,
    pose = 1u << 1,
    render_pending = 1u << 2,
    pose_applied = 1u << 3,
    objects_changed = 1u << 4,
    sky_light_changed = 1u << 5,
};

}

template <>
inline constexpr bool is_flag_enum<nolimits::RollThingChange> = true;

namespace nolimits {

struct RenderedObject {
    engine::IntrusivePointer<engine::GameObject> object;
    engine::Matrix4x3rm<float> local_frame;
};

struct RestraintAnimation {
    std::vector<engine::IntrusivePointer<engine::GameObject>> objects;
    double scale = 0;
    double value = -1.0;
};

bool set_animation_time(engine::GameObject& object, double time);

struct WheelAnimation {
    engine::IntrusivePointer<engine::GameObject> object;
    std::string name;
    float rate = 0;
    float phase = 0;
    float rotation_scale = 0;
    bool flip_rotation = false;
};

struct NamedFrameBinding {
    char const* name = nullptr;
    engine::Matrix4x3rm<float> const* frame = nullptr;
};

struct RollThing : engine::EntityMessageDelegateInterface {
    explicit RollThing(std::int32_t index);
    ~RollThing() override;
    bool on_entity_message(engine::GameObject* sender, void* message) override;
    virtual void set_on_track(bool all_bogies_on_track);
    virtual void update_object_frames() = 0;
    virtual Gear* balancing_gear() const = 0;
    virtual void reset(void* context);
    virtual void update(float time_step);
    virtual void update_animations();
    virtual engine::Matrix4x3rm<double> const* current_frame() const;
    virtual void apply_pose();
    virtual Car* carrier() const;

    std::vector<RenderedObject> rendered_objects;
    NLTrain* train = nullptr;
    std::vector<RestraintAnimation> restraint_animations;
    std::vector<engine::IntrusivePointer<engine::GameObject>> view_points;
    std::vector<WheelAnimation> wheel_animations;
    float sky_light_factor = 1;
    float applied_sky_light_factor = 1;
    std::uint16_t car_index = 0;
    RollThingChange change_flags = {};
    bool on_track = false;
    bool harness_objects_animated = false;

    void update_rendered_objects();
    void add_rendered_object(engine::GameObject* object, engine::Matrix4x3rm<float> const* frame);
    void collect_animated_objects();
    void update_harness_animation();
    void shrink_rendered_objects();
    void release_scene_objects();
    void animate_wheels();
    void apply_named_frames(std::int32_t count, NamedFrameBinding const* bindings);
    void view_frame(engine::Matrix4x3rm<float>& frame) const;
    void view_position(engine::Vector3<float>& position) const;
    void set_sky_light_factor(float factor);

    void mark_changed(RollThingChange change) {
        change_flags |= change;
    }

    void clear_change(RollThingChange change) {
        change_flags &= ~change;
    }

    bool has_changed(RollThingChange change) const {
        return has_flag(change_flags, change);
    }

    void apply_pose_if_changed();
    void update_animations(bool visible);
    void animate();
};

struct Car : RollThing {
    explicit Car(std::int32_t index);
    void update_object_frames() override;
    engine::Matrix4x3rm<double> const* current_frame() const override;
    virtual void update_frame() = 0;
    virtual void update_after_frames();
    virtual void randomize_passengers();
    virtual void set_swing_unlocked(bool unlocked);
    virtual void set_spin_unlocked(bool unlocked);

    engine::Matrix4x3rm<double> frame;
};

struct ScenicRailroadLocoCar;

enum class ChuffPhase {
    idle,
    first,
    second,
    third,
};

enum class LocoState {
    initial,
    idle,
    running,
};

template <typename Base>
struct VekomaMK1102Car : Base {
    explicit VekomaMK1102Car(std::int32_t index);
    void update_frame() override;
    void apply_pose() override;
    void reset(void* context) override;
    void update_object_frames() override;

    engine::Matrix4x3rm<float> render_frame;
    engine::Matrix4x3rm<float> rotated_render_frame;
    double four_dimensional_parameter = 0;
};

template <typename Base>
struct Arrow4DCar : Base {
    explicit Arrow4DCar(std::int32_t index);
    void update_frame() override;
    void apply_pose() override;
    void reset(void* context) override;
    void update_object_frames() override;

    engine::Matrix4x3rm<float> render_frame;
    engine::Matrix4x3rm<float> seat_frame;
    engine::Matrix4x3rm<float> chassis_frame;
    std::array<engine::Matrix4x3rm<float>, 2> wheel_frames;
    std::array<engine::Matrix4x3rm<float>, 2> arm_frames;
    double four_dimensional_parameter = 0;
    double pitch = 0;
    std::array<double, 4> steering_angles = {};
    Averager<double, 16> speed_average;
};

template <typename Base>
struct SwingingCar : Base {
    SwingingCar(std::int32_t index, std::array<double, 6> const* parameters);
    void update(float time_step) override;
    void reset(void* context) override;
    void apply_pose() override;
    void update_object_frames() override;
    void update_animations() override;
    void set_swing_unlocked(bool unlocked) override;

    engine::Matrix4x3rm<float> render_frame;
    engine::Matrix4x3rm<float> swung_render_frame;
    std::array<engine::Matrix4x3rm<float>, 2> lower_link_frames;
    std::array<engine::Matrix4x3rm<float>, 2> upper_link_frames;
    SwingModel swing_model;
    engine::Vector2<float> upper_pivot;
    engine::Vector2<float> lower_pivot;
    bool swing_unlocked = false;
};

struct CylinderFrames {
    engine::Matrix4x3rm<float> moving_part_frame;
    engine::Matrix4x3rm<float> fixed_part_frame;
};

struct CylinderPivots {
    engine::Vector3<float> moving_pivot;
    engine::Vector3<float> fixed_pivot;
};

void align_cylinder_frames(engine::Matrix4x3rm<float> const& fixed_frame, engine::Matrix4x3rm<float> const& inverse_rotation,
                           engine::Matrix4x3rm<float> const& moving_frame, engine::Matrix4x3rm<float> const& rotation,
                           engine::Vector3<float> const& fixed_pivot, engine::Vector3<float> const& moving_pivot, engine::Matrix4x3rm<float>& fixed_part_frame,
                           engine::Matrix4x3rm<float>& moving_part_frame);

template <typename Base>
struct VekomaFlyerCar : Base {
    VekomaFlyerCar(std::int32_t index, FlyerCarParameters const* parameters);
    void update(float time_step) override;
    void apply_pose() override;
    void update_object_frames() override;

    engine::Matrix4x3rm<float> render_frame;
    engine::Matrix4x3rm<float> tilted_render_frame;
    std::array<CylinderFrames, 3> cylinder_frames;
    std::array<engine::Matrix4x3rm<float>, 2> seat_part_frames;
    engine::Vector2<float> tilt_pivot;
    float tilt_angle = 0;
    float flyer_position = 0;
    std::array<CylinderPivots, 3> cylinder_pivots;
    std::array<engine::Vector3<float>, 2> seat_part_offsets;
    std::array<std::uint8_t, 3> cylinders_present = {};
    std::array<std::uint8_t, 2> seat_parts_present = {};
};

template <typename Base>
struct BAndMFlyerCar : Base {
    BAndMFlyerCar(std::int32_t index, FlyerCarParameters const* parameters);
    void update(float time_step) override;
    void apply_pose() override;
    void update_object_frames() override;
    bool pose_linkage(engine::Matrix4x3rm<float> const& tilt);

    engine::Matrix4x3rm<float> render_frame;
    engine::Matrix4x3rm<float> tilted_render_frame;
    engine::Matrix4x3rm<float> upper_link_frame;
    engine::Matrix4x3rm<float> lower_link_frame;
    CylinderFrames cylinder_frames;
    std::array<engine::Matrix4x3rm<float>, 2> seat_part_frames;
    engine::Vector2<float> tilt_pivot;
    float tilt_angle = 0;
    float flyer_position = 0;
    std::array<CylinderPivots, 3> cylinder_pivots;
    std::array<engine::Vector3<float>, 2> seat_part_offsets;
    std::array<std::uint8_t, 3> cylinders_present = {};
    std::array<std::uint8_t, 2> seat_parts_present = {};
};

}
