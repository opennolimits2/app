#include "engine/file.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/ref_object.hpp"
#include "engine/renderer.hpp"
#include "engine/spin_lock.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/editor_window_helpers.hpp"
#include "nolimits/external_ride_camera.hpp"
#include "nolimits/input_activity.hpp"
#include "nolimits/interaction_object.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/park.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_command.hpp"
#include "nolimits/registerable_entity_object.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/settings_command.hpp"
#include "nolimits/settings_command_list.hpp"
#include "nolimits/user_interface.hpp"
#include "nolimits/various_types.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
namespace {
engine::SpinLock registered_script_cameras_lock;
std::vector<void*> registered_script_cameras;

}

void show_ride_hint() {
    if (attraction_mode()) {
        return;
    }
    if (head_mounted_mode() && head_mounted_pointer_active) {
        if (!head_mounted_view_mirrored) {
            return;
        }
        input_activity();
        auto const glyph = controller_action_glyph(nullptr, ControllerButton::left_stick_click, true);
        MainCommandQueue::instance()->post_glyph_hint(glyph, "Press %s for Menu", "Press Left Thumb Button for Menu");
        return;
    }
    if (!controller_input_active) {
        auto const* const command = mutable_settings()->command_list.find_command(static_cast<std::uint8_t>(PlayCommand::quick_help));
        if (command == nullptr) {
            return;
        }
        std::string key_text;
        command->input_text(key_text, true);
        if (key_text.empty()) {
            return;
        }
        std::string message = "Press ";
        message.append(key_text);
        message.append(" for ");
        message.append(command->name);
        MainCommandQueue::instance()->post_message(message.c_str());
        return;
    }
    auto const glyph = action_glyph(input_activity(), ControllerAction::controller_mapping, true);
    MainCommandQueue::instance()->post_glyph_hint(glyph, "Press %s for Controller Mapping", "Press Back for Controller Mapping");
}

void register_script_camera(ExternalRideCamera* camera) {
    if (camera == nullptr) {
        return;
    }
    registered_script_cameras_lock.lock();
    if (!camera->registered) {
        camera->registered = true;
        registered_script_cameras.emplace_back(static_cast<void*>(camera));
    }
    registered_script_cameras_lock.unlock();
}

engine::SpinLock& registered_interaction_objects_lock() {
    static engine::SpinLock lock;
    return lock;
}

std::vector<void*>& registered_interaction_objects() {
    static std::vector<void*> objects;
    return objects;
}

void register_interaction_object(NLInteractionObject* object) {
    if (object == nullptr) {
        return;
    }
    auto& lock = registered_interaction_objects_lock();
    lock.lock();
    if (!object->registered) {
        object->registered = true;
        registered_interaction_objects().emplace_back(static_cast<void*>(object));
    }
    lock.unlock();
}

namespace {

void remove_registered_entity(engine::SpinLock& lock, std::vector<void*>& queue, RegisterableEntityObject* object, void const* entry) {
    lock.lock();
    if (object->registered) {
        if (auto const position = std::find(queue.begin(), queue.end(), entry); position != queue.end()) {
            queue.erase(position);
            object->registered = false;
        }
    }
    lock.unlock();
}
}

void RegisterableEntityObject::unregister_registered_entity() {
    auto const* const camera = query_interface(external_ride_camera_interface_identifier());
    if (camera != nullptr) {
        remove_registered_entity(registered_script_cameras_lock, registered_script_cameras, this, camera);
        return;
    }
    auto const* const interaction = query_interface(interaction_object_interface_identifier());
    if (interaction == nullptr) {
        return;
    }
    remove_registered_entity(registered_interaction_objects_lock(), registered_interaction_objects(), this, interaction);
}

engine::IntrusivePointer<engine::RefObject> find_nearest_script_camera(engine::Vector3<float> const* position) {
    engine::IntrusivePointer<engine::RefObject> result;
    registered_script_cameras_lock.lock();
    ExternalRideCamera* nearest = nullptr;
    auto nearest_distance = 0.0f;
    for (auto* const entry : registered_script_cameras) {
        auto* const camera = static_cast<ExternalRideCamera*>(entry);
        if (!camera->enter_warp_point_enabled) {
            continue;
        }
        auto const offset_x = position->x - camera->enter_warp_position.x;
        auto const offset_y = position->y - camera->enter_warp_position.y;
        auto const offset_z = position->z - camera->enter_warp_position.z;
        auto const squared_y = offset_y * offset_y;
        auto const squared_xy = offset_x * offset_x + squared_y;
        auto const distance = offset_z * offset_z + squared_xy;
        auto const squared_radius = camera->enter_warp_radius * camera->enter_warp_radius;
        if (distance > squared_radius || std::isunordered(distance, squared_radius)) {
            continue;
        }
        if (distance < nearest_distance || nearest == nullptr) {
            nearest = camera;
            nearest_distance = distance;
        }
    }
    if (nearest != nullptr) {
        result = engine::IntrusivePointer<engine::RefObject>::retained(nearest);
    }
    registered_script_cameras_lock.unlock();
    return result;
}

}
