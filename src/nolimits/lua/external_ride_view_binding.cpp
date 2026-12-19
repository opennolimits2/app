#include "nolimits/lua/external_ride_view_binding.hpp"

#include "engine/spin_lock.hpp"
#include "nolimits/external_ride_camera.hpp"
#include "nolimits/lua/engine_access.hpp"
#include "nolimits/lua/math3d_binding.hpp"
#include "nolimits/main.hpp"
#include "nolimits/play.hpp"

#include <algorithm>
#include <mutex>
#include <string>
#include <vector>

namespace nolimits {

engine::SpinLock& external_ride_camera_lock();
void sanitize_external_camera_matrix(engine::Matrix4x4<float>& matrix);

}

namespace nolimits::lua {

namespace {

void set_label(ExternalRideView const& view, std::string const& label) {
    std::lock_guard const lock(external_ride_camera_lock());
    view.camera->label = label;
}

void set_camera_matrix(ExternalRideView const& view, Matrix4x4f matrix) {
    sanitize_external_camera_matrix(matrix);
    std::lock_guard const lock(external_ride_camera_lock());
    view.camera->set_matrix(matrix);
}

void set_enter_warp_point(ExternalRideView const& view, Vector3f const& position, float radius) {
    std::lock_guard const lock(external_ride_camera_lock());
    view.camera->enter_warp_position = position;
    view.camera->enter_warp_radius = std::max(radius, 0.0f);
}

}

ExternalRideView create_external_ride_view() {
    if (Play::instance() == nullptr) {
        throw sol::error("External ride views need the play mode");
    }
    auto& camera = created_external_ride_cameras().emplace_back(create_external_ride_camera());
    return {.camera = camera.get()};
}

std::vector<engine::IntrusivePointer<ExternalRideCamera>>& created_external_ride_cameras() {
    static auto* const cameras = new std::vector<engine::IntrusivePointer<ExternalRideCamera>>;
    return *cameras;
}

void bind_external_ride_view(sol::table types) {
    types.new_usertype<ExternalRideView>(
        "external_ride_view", sol::no_constructor,
        "label", sol::writeonly_property(&set_label),
        "camera_matrix", sol::writeonly_property(&set_camera_matrix),
        "set_enter_warp_point", &set_enter_warp_point);
}

}
