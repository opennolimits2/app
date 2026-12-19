#pragma once

#include "nolimits/g_force_accumulator.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/quaternion.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "engine/linear_algebra.hpp"
#include "nolimits/ride_camera_lean.hpp"
#include "nolimits/ride_camera_shake.hpp"
#include "nolimits/ride_head_motion.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace engine {

struct JobState;

}

namespace engine::gui {

struct BitmapLoader;
struct GUIObject;
struct View;
struct Window;

}

namespace nolimits {

struct ControllerVibration;

enum class RideControlCategory;
struct ControlName;

struct BlockNode;
struct NLCoaster;
struct ExternalRideCamera;
struct RideControl;
struct NLTrain;
struct StationStateMachine;
enum class StationRequest;

struct Ride {
    engine::IntrusivePointer<NLCoaster> coaster;
    std::int32_t train_index = -1;
    std::int32_t car_index = -1;
    std::int32_t seat_index = -1;
    bool active = false;
    bool valid = false;
    engine::Matrix4x3rm<float> view_matrix = engine::Matrix4x3rm<float>::identity();
    engine::Matrix4x3rm<float> camera_matrix = engine::Matrix4x3rm<float>::identity();
    engine::Matrix4x3rm<float> car_frame = engine::Matrix4x3rm<float>::identity();
    engine::Vector3<float> car_position;
    std::vector<std::unique_ptr<RideControl>> controls;
    RideHeadMotion head_motion{.reset = true};
    RideCameraShake camera_shake;
    RideCameraLean camera_lean;
    GForceAccumulator g_force_accumulator{.averaging = true};
    engine::Vector4<double> accumulated_force;
    std::vector<engine::IntrusivePointer<ExternalRideCamera>> listeners;

    NLTrain* train() const;
    bool g_force(engine::Vector4<double>& result) const;
    bool train_velocity(double* velocity) const;
    bool camera_pose(engine::Vector3<float>* position, engine::Quaternion<float>* orientation) const;
    void reset_view();
    void select_next_train();
    void select_next_car();
    void select_next_seat();
    bool ensure_selection();
    bool train_has_view_points(std::int32_t index) const;
    std::int32_t selected_train_view_point_car_count() const;
    std::uint64_t selected_car_view_point_count() const;
    void select_train(std::int32_t index);
    void select_car(std::int32_t index);
    void select_seat(std::int32_t index);
    void update_camera(float time_step);
    void update(float time_step);
    bool emergency_stop() const;
    void set_emergency_stop(bool enabled);
    void set_paused(bool paused);
    std::string name() const;
    bool describe_selection(std::string* description) const;
    void open_harness(engine::Vector3<float> const& viewer);
    void close_harness(engine::Vector3<float> const& viewer);
    void open_gates(engine::Vector3<float> const& viewer);
    void close_gates(engine::Vector3<float> const& viewer);
    void disengage_platform(engine::Vector3<float> const& viewer);
    void engage_platform(engine::Vector3<float> const& viewer);
    void unlock_flyer_car(engine::Vector3<float> const& viewer);
    void lock_flyer_car(engine::Vector3<float> const& viewer);
    void dispatch(engine::Vector3<float> const& viewer);
    void request_at_nearest_station(engine::Vector3<float> const& viewer, StationRequest request);
    StationStateMachine const* station_state_machine(engine::Vector3<float> const& viewer, bool skip_automatic_dispatch);
    Ride(NLCoaster* owning_coaster, std::uint32_t ride_index);
    Ride(Ride const&) = delete;
    Ride& operator=(Ride const&) = delete;
    ~Ride();
    void build_station_controls(engine::JobState* job, engine::RefObject* event_callback, engine::gui::View* container, engine::gui::BitmapLoader* bitmap_loader);
    void build_train_controls(engine::JobState* job, engine::RefObject* event_callback, engine::gui::View* container, engine::gui::BitmapLoader* bitmap_loader);
    void build_special_track_controls(engine::JobState* job, engine::RefObject* event_callback, engine::gui::View* container, engine::gui::BitmapLoader* bitmap_loader);
    void build_block_controls(engine::JobState* job, engine::RefObject* event_callback, engine::gui::View* container, engine::gui::BitmapLoader* bitmap_loader);
    void build_device_controls(engine::JobState* job, engine::RefObject* event_callback, engine::gui::View* container, engine::gui::BitmapLoader* bitmap_loader);
    void add_block_station_controls(NLCoaster& coaster);
    void add_station_controls(NLCoaster& coaster, BlockNode* node, StationStateMachine const* station);
    void add_train_controls(NLCoaster& coaster, std::uint32_t ride_index, std::string& name);
    void add_device_controls(NLCoaster& coaster, std::string& name);
    void add_special_track_controls(NLCoaster& coaster, std::vector<ControlName>& names);
    void add_block_controls(NLCoaster& coaster, std::vector<ControlName>& names);
    void build_category_controls(engine::JobState* job, engine::RefObject* event_callback, engine::gui::View* container, engine::gui::BitmapLoader* bitmap_loader,
                                 RideControlCategory category);
    bool ride_on_active_section(NLTrain const* ridden_train) const;
    void update_ride_vibration(ControllerVibration* vibration, NLTrain** ridden_train);
    RideControl* find_active_control(engine::gui::GUIObject* source, std::int32_t& button);

private:
    template <typename Elements>
    static decltype(auto) checked_element(Elements const& elements, std::size_t index);
    template <typename Control, typename... Arguments>
    void add_control(Arguments&&... arguments);
    void add_listeners(NLCoaster& owner_coaster, NLTrain* listened_train, std::int32_t listened_train_index, std::uint32_t ride_index, std::string& label_text);
    static void embed_control_content(engine::gui::View* container, engine::IntrusivePointer<engine::gui::View> const* content_reference);
};

void build_ride_control_panel(engine::JobState* job, Ride* ride, engine::gui::Window* window, engine::RefObject* bitmap_loader);

}
