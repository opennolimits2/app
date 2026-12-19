#include "nolimits/ride.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/scroll_view.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/text_format.hpp"
#include "nolimits/brake_device.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/control_panel_layout.hpp"
#include "nolimits/device.hpp"
#include "nolimits/external_ride_camera.hpp"
#include "nolimits/lua/engine_access.hpp"
#include "nolimits/main.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/ride_camera_lean.hpp"
#include "nolimits/ride_camera_shake.hpp"
#include "nolimits/ride_control.hpp"
#include "nolimits/ride_control_panel.hpp"
#include "nolimits/ride_head_motion.hpp"
#include "nolimits/section.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/station.hpp"
#include "nolimits/train.hpp"
#include "nolimits/units.hpp"
#include "nolimits/vector3_averager.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr auto SMALLEST_LENGTH = 0x1p-22f;
constexpr auto MAXIMUM_HEAD_OFFSET = 0.04f;

template <typename Ring>
std::int32_t previous_slot(std::int32_t slot, Ring const& ring) {
    auto last = static_cast<std::int32_t>(ring.size()) - 1;
    return slot < 1 ? slot + last : slot - 1;
}

template <typename Ring>
std::int32_t next_slot(std::int32_t slot, Ring const& ring) {
    auto next = slot + 1;
    return next == static_cast<std::int32_t>(ring.size()) ? 0 : next;
}
}

engine::Vector3<float> Vector3Averager::average() const {
    if (count == 0) {
        engine::throw_runtime_exception("averager: no value added yet");
    }
    auto sum = samples[index];
    if (count < 2) {
        return sum;
    }
    auto slot = index;
    for (auto remaining = count - 1; remaining != 0; --remaining) {
        slot = previous_slot(slot, samples);
        sum = sum + samples[slot];
    }
    return sum * static_cast<float>(inverse_count);
}

void RideHeadMotion::update(float time_step, engine::Matrix4x3rm<float>& matrix) {
    auto const position = matrix.translation();
    if (reset) {
        acceleration_history.index = 0;
        acceleration_history.count = 0;
        acceleration_history.inverse_count = 0;
        previous_position = position;
        previous_velocity = {};
        offset_velocity = {};
        offset = {};
        previous_time_step = 0;
        pending_time = 0;
        reset = false;
        return;
    }
    pending_time = pending_time + time_step;
    auto elapsed = pending_time;
    if (!(elapsed >= 0x1p-21f)) {
        return;
    }
    auto velocity = (position - previous_position) / elapsed;
    previous_position = position;
    auto average_step = (elapsed + previous_time_step) * 0.5f;
    auto acceleration = (velocity - previous_velocity) / average_step;
    previous_velocity = velocity;
    previous_time_step = elapsed;
    auto magnitude = length(acceleration);
    auto direction = acceleration * (1 / magnitude);
    if (magnitude < SMALLEST_LENGTH) {
        direction = {};
        magnitude = 0;
    }
    magnitude = std::min(magnitude, 49.050003f);
    acceleration_history.index = next_slot(acceleration_history.index, acceleration_history.samples);
    acceleration_history.samples[acceleration_history.index] = direction * magnitude;
    if (acceleration_history.count <= 9) {
        acceleration_history.count = acceleration_history.count + 1;
        acceleration_history.inverse_count = 1.0 / static_cast<double>(acceleration_history.count);
    }
    auto average = acceleration_history.average();
    auto frequency = 2.0f / std::fmax(elapsed * 3.3f, 0.14f);
    auto stiffness = frequency * frequency;
    auto damping = (frequency + frequency) * 0.75f;
    auto restoring = offset * stiffness + offset_velocity * damping;
    auto new_offset_velocity = offset_velocity + (average - restoring) * elapsed;
    auto moved = offset + (offset_velocity + new_offset_velocity) * 0.5f * elapsed;
    offset_velocity = new_offset_velocity;
    auto moved_length = length(moved);
    engine::Vector3<float> unit;
    auto scale = 0.0f;
    if (!(moved_length < SMALLEST_LENGTH)) {
        unit = moved * (1 / moved_length);
        scale = moved_length;
        if (moved_length > MAXIMUM_HEAD_OFFSET) {
            offset_velocity = {};
            scale = MAXIMUM_HEAD_OFFSET;
        }
    }
    offset = unit * scale;
    pending_time = 0;
    matrix.rows[0][3] = matrix.rows[0][3] - offset.x;
    matrix.rows[1][3] = matrix.rows[1][3] - offset.y;
    matrix.rows[2][3] = matrix.rows[2][3] - offset.z;
}

void RideCameraLean::update(float speed, engine::Vector3<float> const& look_ahead, engine::Matrix4x3rm<float>& matrix) {
    auto inverse = matrix;
    inverse.invert_rigid();
    engine::Vector3<float> local;
    engine::transform_point_matrix4x3rm_dispatched(inverse, look_ahead, local);
    index = next_slot(index, speeds);
    speeds[index] = speed;
    if (count <= 15) {
        count = count + 1;
        inverse_count = 1.0 / static_cast<double>(count);
        if (count == 0) {
            engine::throw_runtime_exception("averager: no value added yet");
        }
    }
    auto average = speed;
    if (count > 1) {
        auto slot = index;
        for (auto remaining = count - 1; remaining != 0; --remaining) {
            slot = previous_slot(slot, speeds);
            average = average + speeds[slot];
        }
        average = static_cast<float>(inverse_count * static_cast<double>(average));
    }
    auto elevation = std::atan2(local.y, std::sqrt(local.x * local.x + local.z * local.z));
    auto heading = std::atan2(-local.x, -local.z);
    auto factor = average * 0.1f;
    factor = factor > 0 ? std::fmin(factor, 1.0f) : 0.0f;
    auto yaw = heading * factor;
    matrix.rotate_locally_around_x(elevation * factor);
    matrix.rotate_locally_around_y(yaw);
}

bool Ride::g_force(engine::Vector4<double>& result) const {
    if (valid) {
        result = {
            .x = units::g_force(accumulated_force.x),
            .y = -units::g_force(accumulated_force.y),
            .z = units::g_force(accumulated_force.z),
            .w = units::g_force(accumulated_force.w),
        };
    }
    return valid;
}

NLTrain* Ride::train() const {
    auto const* const owner = coaster.get();
    if (owner == nullptr || train_index == -1) {
        return nullptr;
    }
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(train_index));
    ASSERT_VECTOR_INDEX(index, owner->trains.size());
    return owner->trains[index].get();
}

bool Ride::train_velocity(double* result) const {
    auto const* const owner = coaster.get();
    if (owner == nullptr || train_index == -1) {
        return false;
    }
    auto const index = static_cast<std::size_t>(static_cast<std::int64_t>(train_index));
    ASSERT_VECTOR_INDEX(index, owner->trains.size());
    *result = owner->trains[index]->velocity;
    return true;
}

void Ride::reset_view() {
    valid = false;
    view_matrix = engine::Matrix4x3rm<float>::identity();
    camera_matrix = engine::Matrix4x3rm<float>::identity();
    car_frame = engine::Matrix4x3rm<float>::identity();
    car_position = {};
    head_motion.reset = true;
    camera_lean.index = 0;
    camera_lean.count = 0;
    camera_shake.time = 0;
    camera_lean.inverse_count = 0;
    g_force_accumulator.reset();
}

void Ride::select_next_train() {
    reset_view();
    if (coaster != nullptr) {
        auto const& owner = *coaster;
        auto const train_count = static_cast<std::int32_t>(owner.trains.size());
        for (std::int32_t attempt = 0; attempt < train_count; ++attempt) {
            train_index = train_index + 1 >= train_count ? 0 : train_index + 1;
            auto const& train = *owner.train_pointer_at(static_cast<std::uint32_t>(train_index));
            if (!train.on_track) {
                continue;
            }
            auto const roll_thing_count = train.roll_thing_count();
            for (std::int32_t index = 0; index < roll_thing_count; ++index) {
                if (static_cast<std::int32_t>(train.roll_thing(index)->view_points.size()) > 0) {
                    update_camera(0.0f);
                    return;
                }
            }
        }
    }
    train_index = -1;
}

void Ride::select_next_car() {
    reset_view();
    if (coaster == nullptr || train_index < 0) {
        car_index = -1;
        return;
    }
    auto const& owner = *coaster;
    if (train_index >= static_cast<std::int32_t>(owner.trains.size())) {
        car_index = -1;
        return;
    }
    auto const& train = *owner.train_pointer_at(static_cast<std::uint32_t>(train_index));
    auto const car_count = train.view_point_roll_thing_count();
    if (car_count == 0) {
        car_index = -1;
        return;
    }
    car_index = car_index + 1 >= car_count ? 0 : car_index + 1;
    auto const seat_count = static_cast<std::int32_t>(train.view_point_roll_thing(car_index)->view_points.size());
    if (seat_count < 1) {
        car_index = -1;
        return;
    }
    if (seat_index >= seat_count) {
        seat_index = 0;
    }
    update_camera(0.0f);
}

void Ride::select_next_seat() {
    reset_view();
    if (coaster == nullptr || train_index < 0) {
        seat_index = -1;
        return;
    }
    auto const& owner = *coaster;
    if (train_index >= static_cast<std::int32_t>(owner.trains.size()) || car_index < 0) {
        seat_index = -1;
        return;
    }
    auto const& train = *owner.train_pointer_at(static_cast<std::uint32_t>(train_index));
    if (car_index >= train.view_point_roll_thing_count()) {
        seat_index = -1;
        return;
    }
    auto const seat_count = static_cast<std::int32_t>(train.view_point_roll_thing(car_index)->view_points.size());
    if (seat_count == 0) {
        seat_index = -1;
        return;
    }
    seat_index = seat_index + 1 < seat_count && seat_index > -2 ? seat_index + 1 : 0;
    update_camera(0.0f);
}

bool Ride::ensure_selection() {
    constexpr std::int32_t UNSELECTED = -1;
    if (coaster == nullptr) {
        return false;
    }
    if (train_index == UNSELECTED) {
        select_next_train();
        if (train_index == UNSELECTED) {
            return false;
        }
    }
    if (car_index == UNSELECTED) {
        select_next_car();
        if (train_index == UNSELECTED || car_index == UNSELECTED) {
            return false;
        }
    }
    if (seat_index == UNSELECTED) {
        select_next_seat();
        if (train_index == UNSELECTED) {
            return false;
        }
    }
    if (car_index == UNSELECTED) {
        return false;
    }
    return seat_index != UNSELECTED;
}

bool Ride::train_has_view_points(std::int32_t index) const {
    if (index < 0 || coaster == nullptr) {
        return false;
    }
    auto const& owner = *coaster;
    if (static_cast<std::int32_t>(owner.trains.size()) <= index) {
        return false;
    }
    auto const& train = *owner.train_pointer_at(static_cast<std::uint32_t>(index));
    if (!train.on_track) {
        return false;
    }
    auto const last = train.roll_thing_count() - 1;
    if (last < 0) {
        return false;
    }
    for (std::int32_t roll_thing = 0;; ++roll_thing) {
        auto const found = static_cast<std::int32_t>(train.roll_thing(roll_thing)->view_points.size()) > 0;
        if (found || last == roll_thing) {
            return found;
        }
    }
}

std::int32_t Ride::selected_train_view_point_car_count() const {
    if (coaster == nullptr || train_index == -1) {
        return 0;
    }
    auto const* const train = coaster->train_pointer_at(static_cast<std::uint32_t>(train_index));
    if (train == nullptr || !train->on_track) {
        return 0;
    }
    return train->view_point_roll_thing_count();
}

std::uint64_t Ride::selected_car_view_point_count() const {
    if (coaster == nullptr || train_index == -1) {
        return 0;
    }
    auto const* const train = coaster->train_pointer_at(static_cast<std::uint32_t>(train_index));
    if (train == nullptr) {
        return 0;
    }
    auto const selected_car = car_index;
    if (selected_car < 0 || selected_car >= train->view_point_roll_thing_count()) {
        return 0;
    }
    auto const* const roll_thing = train->view_point_roll_thing(car_index);
    if (roll_thing == nullptr) {
        return 0;
    }
    return roll_thing->view_points.size();
}

void Ride::select_train(std::int32_t index) {
    train_index = index - 1;
    select_next_train();
    update_camera(0.0f);
}

void Ride::select_car(std::int32_t index) {
    car_index = index - 1;
    select_next_car();
    update_camera(0.0f);
}

void Ride::select_seat(std::int32_t index) {
    seat_index = index - 1;
    select_next_seat();
    update_camera(0.0f);
}

void Ride::update_camera(float time_step) {
    auto const virtual_reality = head_mounted_mode();
    valid = false;
    if (coaster == nullptr) {
        return;
    }
    if (train_index == -1) {
        select_next_train();
        if (train_index == -1) {
            return;
        }
    }
    if (car_index == -1) {
        select_next_car();
        if (train_index == -1 || car_index == -1) {
            return;
        }
    }
    if (seat_index == -1) {
        select_next_seat();
        if (train_index == -1) {
            return;
        }
    }
    if (car_index == -1 || seat_index == -1) {
        return;
    }
    auto const& owner = *coaster;
    if (!owner.view_point_matrix(train_index, car_index, seat_index, &camera_matrix, &car_frame, &car_position)) {
        return;
    }
    auto const& train = *owner.train_pointer_at(static_cast<std::uint32_t>(train_index));
    view_matrix = camera_matrix;
    if (settings()->ride_view_springs) {
        head_motion.update(time_step, view_matrix);
    }
    engine::Vector3<float> look_ahead = {.x = view_matrix.rows[0][3], .y = view_matrix.rows[1][3], .z = view_matrix.rows[2][3]};
    if (settings()->ride_view_look_ahead && !virtual_reality && !train.reversed && !train.coaster_style->train_shape.no_look_ahead_view &&
        owner.look_ahead_point(train_index, car_index, 5.0f, look_ahead)) {
        camera_lean.update(static_cast<float>(train.velocity), look_ahead, view_matrix);
    }
    if (settings()->ride_view_shakes) {
        camera_shake.update(time_step, static_cast<float>(train.velocity), train.coaster_style->train_shape.roughness_factor, view_matrix);
    }
    valid = true;
    engine::Matrix4x3rm<double> seat_frame;
    engine::convert(camera_matrix, seat_frame);
    seat_frame.translate_locally(0.0, static_cast<double>(-0.22f), 0.0);
    g_force_accumulator.accumulate(seat_frame, train.velocity, time_step, accumulated_force);
}

void Ride::update(float time_step) {
    if (active) {
        update_camera(time_step);
    } else {
        valid = false;
    }
    for (auto const& listener : listeners) {
        auto const& owner = *coaster;
        auto const& train = *owner.train_pointer_at(static_cast<std::uint32_t>(listener->train_index));
        engine::Matrix4x3rm<float> matrix;
        auto const attached = owner.view_point_matrix(listener->train_index, listener->car_index, listener->seat_index, &matrix, nullptr, nullptr);
        auto harness_open = false;
        if (attached) {
            engine::Vector3<float> const ear = {.x = 0, .y = 0, .z = -0.38f};
            engine::Vector3<float> position;
            engine::transform_point_matrix4x3rm_dispatched(matrix, ear, position);
            listener->enter_warp_position = position;
            harness_open = train.harness_position == 1.0f && train.harness_motion != HarnessMotion::closing;
        }
        listener->enter_warp_point_enabled = attached;
        listener->morphing_enabled = harness_open;
    }
}

bool Ride::camera_pose(engine::Vector3<float>* position, engine::Quaternion<float>* orientation) const {
    auto const is_valid = valid;
    if (is_valid) {
        *position = {.x = camera_matrix.rows[0][3], .y = camera_matrix.rows[1][3], .z = camera_matrix.rows[2][3]};
        orientation->set_from_matrix(camera_matrix);
        orientation->normalize();
    }
    return is_valid;
}

StationStateMachine const* Ride::station_state_machine(engine::Vector3<float> const& viewer, bool skip_automatic_dispatch) {
    auto const* const owner = coaster.get();
    if (owner == nullptr) {
        return nullptr;
    }
    StationStateMachine const* nearest = nullptr;
    auto nearest_distance = FLT_MAX;
    for (auto const& station : owner->stations) {
        if (skip_automatic_dispatch && station.state_machine->automatic_dispatch) {
            continue;
        }
        engine::Vector3<float> position;
        station.section->sample_positions(1, &position);
        auto const delta_x = viewer.x - position.x;
        auto const delta_y = viewer.y - position.y;
        auto const delta_z = viewer.z - position.z;
        auto const planar = delta_x * delta_x + delta_y * delta_y;
        auto const distance = delta_z * delta_z + planar;
        if (distance < nearest_distance) {
            nearest = station.state_machine;
            nearest_distance = distance;
        }
    }
    return nearest;
}

void Ride::request_at_nearest_station(engine::Vector3<float> const& viewer, StationRequest request) {
    auto* const station = const_cast<StationStateMachine*>(station_state_machine(viewer, true));
    if (station == nullptr) {
        return;
    }
    station->apply_request(request);
}

bool Ride::emergency_stop() const {
    if (coaster == nullptr) {
        return false;
    }
    return coaster->emergency_stop != 0;
}

void Ride::set_emergency_stop(bool enabled) {
    if (coaster == nullptr) {
        return;
    }
    coaster->set_emergency_stop(enabled);
}

void Ride::set_paused(bool paused) {
    if (coaster == nullptr) {
        return;
    }
    coaster->paused = paused;
}

std::string Ride::name() const {
    std::string result;
    if (coaster != nullptr) {
        auto const& coaster_name = coaster->name();
        if (!coaster_name.empty()) {
            result = coaster_name;
        }
    }
    if (result.empty()) {
        result.assign("Unnamed Ride");
    }
    return result;
}

bool Ride::describe_selection(std::string* description) const {
    if (coaster == nullptr || train_index == -1 || car_index == -1 || seat_index == -1) {
        return false;
    }
    *description = coaster->name();
    description->append(" (T");
    description->append(std::to_string(train_index + 1));
    description->append(", C");
    description->append(std::to_string(car_index + 1));
    description->append(", S");
    description->append(std::to_string(seat_index + 1));
    description->append(")");
    return true;
}

void Ride::open_gates(engine::Vector3<float> const& viewer) {
    request_at_nearest_station(viewer, StationRequest::open_gates);
}

void Ride::close_gates(engine::Vector3<float> const& viewer) {
    request_at_nearest_station(viewer, StationRequest::close_gates);
}

void Ride::open_harness(engine::Vector3<float> const& viewer) {
    request_at_nearest_station(viewer, StationRequest::open_harness);
}

void Ride::close_harness(engine::Vector3<float> const& viewer) {
    request_at_nearest_station(viewer, StationRequest::close_harness);
}

void Ride::engage_platform(engine::Vector3<float> const& viewer) {
    request_at_nearest_station(viewer, StationRequest::engage_platform);
}

void Ride::disengage_platform(engine::Vector3<float> const& viewer) {
    request_at_nearest_station(viewer, StationRequest::disengage_platform);
}

void Ride::unlock_flyer_car(engine::Vector3<float> const& viewer) {
    request_at_nearest_station(viewer, StationRequest::unlock_flyer_car);
}

void Ride::lock_flyer_car(engine::Vector3<float> const& viewer) {
    request_at_nearest_station(viewer, StationRequest::lock_flyer_car);
}

void Ride::dispatch(engine::Vector3<float> const& viewer) {
    request_at_nearest_station(viewer, StationRequest::dispatch);
}

void Ride::add_listeners(NLCoaster& owner_coaster, NLTrain* listened_train, std::int32_t listened_train_index, std::uint32_t ride_index, std::string& label_text) {
    auto const car_count = listened_train->view_point_roll_thing_count();
    if (car_count < 1) {
        return;
    }
    for (std::int32_t listener_car_index = 0; listener_car_index != car_count; ++listener_car_index) {
        auto const seat_total = static_cast<std::int32_t>(listened_train->view_point_roll_thing(listener_car_index)->view_points.size());
        auto const seat_count = seat_total > 0 ? seat_total : 0;
        for (std::int32_t listener_seat_index = 0; listener_seat_index != seat_count; ++listener_seat_index) {
            engine::IntrusivePointer<ExternalRideCamera> listener(lua::create_external_ride_camera());
            listener->enter_warp_point_enabled = false;
            listener->ride_attached = true;
            engine::format_text(label_text, "%s (Train %d, Car %d, Seat %d)", owner_coaster.name().c_str(), listened_train_index + 1, listener_car_index + 1, listener_seat_index + 1);
            listener->label = label_text;
            listener->ride_index = static_cast<std::int32_t>(ride_index);
            listener->train_index = listened_train_index;
            listener->car_index = listener_car_index;
            listener->seat_index = listener_seat_index;
            listener->enter_warp_radius = 1.4f;
            listeners.push_back(std::move(listener));
        }
    }
}

Ride::~Ride() = default;

RideControl* Ride::find_active_control(engine::gui::GUIObject* source, std::int32_t& button) {
    std::int32_t control_index = 0;
    if (std::sscanf(source->identifier.c_str(), "%d.%d", &control_index, &button) != 2) {
        return nullptr;
    }
    if (control_index < 0) {
        return nullptr;
    }
    if (control_index >= static_cast<std::int32_t>(controls.size())) {
        return nullptr;
    }
    ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(control_index), controls.size());

    auto* const control = controls[static_cast<std::size_t>(control_index)].get();
    if (control == nullptr) {
        return nullptr;
    }
    if (!control->active) {
        return nullptr;
    }
    return control;
}

void Ride::build_category_controls(engine::JobState* job, engine::RefObject* event_callback, engine::gui::View* container, engine::gui::BitmapLoader* bitmap_loader,
                                     RideControlCategory category) {
    engine::IntrusivePointer<engine::gui::View> content(new engine::gui::View());
    ControlPanelLayout layout;
    auto cursor = layout.left_margin;
    auto const count = static_cast<std::uint32_t>(controls.size());
    if (static_cast<std::int32_t>(count) >= 1) {
        for (std::uint64_t position = 0; position != count; ++position) {
            ASSERT_VECTOR_INDEX(position, controls.size());

            auto* const control = controls[position].get();
            if (control->category != category) {
                continue;
            }
            control->build_views(job, content.get(), &layout, 0, &cursor, position, event_callback, bitmap_loader);
            control->active = true;
        }
    }
    embed_control_content(container, &content);
}

void Ride::embed_control_content(engine::gui::View* container, engine::IntrusivePointer<engine::gui::View> const* content_reference) {
    ControlPanelLayout layout;
    auto scroll = engine::gui::create_scroll_view();
    auto* const content = content_reference->get();
    auto const bounds = content->children_bounds();
    auto const margin = layout.left_margin;
    auto const child_count = static_cast<std::int32_t>(content->child_views.size());
    if (child_count >= 1) {
        auto const offset_x = margin - bounds.x;
        auto const offset_y = margin - bounds.y;
        for (std::int32_t index = 0; index != child_count; ++index) {
            auto child = content->child_view_at(index);
            auto area = child->rect;
            area.x = offset_x + area.x;
            area.y = offset_y + area.y;
            engine::gui::set_rect(*child, area);
        }
    }
    content->set_sized_by_children(true, margin, margin);
    engine::gui::set_rect(*content, {.x = 0, .y = 0, .width = margin * 2 + bounds.width, .height = margin * 2 + bounds.height});
    scroll->add_child(content);
    engine::gui::Attachment attachment{.left = true, .right = true, .top = true, .bottom = true};
    scroll->set_attachment(attachment);
    container->add_child(scroll.get());
}

void Ride::build_station_controls(engine::JobState* job, engine::RefObject* event_callback, engine::gui::View* container, engine::gui::BitmapLoader* bitmap_loader) {
    build_category_controls(job, event_callback, container, bitmap_loader, RideControlCategory::station);
}

void Ride::build_train_controls(engine::JobState* job, engine::RefObject* event_callback, engine::gui::View* container, engine::gui::BitmapLoader* bitmap_loader) {
    build_category_controls(job, event_callback, container, bitmap_loader, RideControlCategory::train);
}

void Ride::build_special_track_controls(engine::JobState* job, engine::RefObject* event_callback, engine::gui::View* container,
                                          engine::gui::BitmapLoader* bitmap_loader) {
    build_category_controls(job, event_callback, container, bitmap_loader, RideControlCategory::special_track);
}

void Ride::build_block_controls(engine::JobState* job, engine::RefObject* event_callback, engine::gui::View* container, engine::gui::BitmapLoader* bitmap_loader) {
    build_category_controls(job, event_callback, container, bitmap_loader, RideControlCategory::block);
}

void Ride::build_device_controls(engine::JobState* job, engine::RefObject* event_callback, engine::gui::View* container, engine::gui::BitmapLoader* bitmap_loader) {
    ControlPanelLayout layout;
    engine::IntrusivePointer<engine::gui::View> content(new engine::gui::View());
    auto const count = static_cast<std::uint32_t>(controls.size());
    std::int32_t device_count = 0;
    for (auto const& control : controls) {
        if (control->category == RideControlCategory::device) {
            ++device_count;
        }
    }
    auto const root = std::sqrt(static_cast<double>(device_count));
    auto const scaled = root * (4.0 / 3.0);
    auto const rounded_up = static_cast<std::int32_t>(std::ceil(scaled));
    auto const columns = rounded_up > 1 ? rounded_up : 1;
    auto cursor = layout.left_margin;
    if (static_cast<std::int32_t>(count) >= 1) {
        std::int32_t row = 0;
        std::int32_t column = 0;
        for (std::uint64_t position = 0; position != count; ++position) {
            ASSERT_VECTOR_INDEX(position, controls.size());

            auto* const control = controls[position].get();
            if (control->category != RideControlCategory::device) {
                continue;
            }
            if (column == 0) {
                cursor = layout.left_margin;
            }
            control->build_views(job, content.get(), &layout, row, &cursor, position, event_callback, bitmap_loader);
            control->active = true;
            auto const next = column + 1;
            column = next >= columns ? 0 : next;
            row = next >= columns ? row + 1 : row;
        }
    }
    embed_control_content(container, &content);
}
}
