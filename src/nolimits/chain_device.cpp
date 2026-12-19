#include "nolimits/chain_device.hpp"

#include "nolimits/brake_device.hpp"
#include "nolimits/bwd_off_fwd_switchable_device.hpp"
#include "nolimits/device.hpp"
#include "nolimits/final_render_advance_chain_message.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/play_session.hpp"

#include <cmath>
#include <vector>

namespace nolimits {
void ChainDevice::update_scene_objects() {
    if (travel == 0) {
        return;
    }
    if (render_chain != nullptr) {
        advance_render_chain(travel);
    }
    travel = 0;
}

void ChainDevice::set_direction(DeviceDirection new_direction) {
    if (direction != new_direction) {
        if (new_direction == DeviceDirection::forward || new_direction == DeviceDirection::backward) {
            if (sound.sound != nullptr) {
                sound.sound->play(1.0f);
            }
        } else if (new_direction == DeviceDirection::off && sound.sound != nullptr) {
            sound.sound->stop(1.0f);
        }
    }
    direction = new_direction;
}

void ChainDevice::configure(double speed, double acceleration, double deceleration) {
    nominal_speed = std::fabs(speed);
    nominal_acceleration = std::fabs(acceleration);
    nominal_deceleration = std::fabs(deceleration);
}

double ChainDevice::speed() const {
    return running_speed;
}

void ChainDevice::set_creep(bool new_creep) {
    creep = new_creep;
}

bool ChainDevice::supports_creep() const {
    return true;
}

void ChainDevice::release_sounds() {
    running_speed = 0;
    sound.reset();
}

void ChainDevice::release_scene_objects() {
    scene_objects.clear();
    render_chain.reset();
}

void ChainDevice::set_render_chain(engine::Entity* entity) {
    if (render_chain.get() == entity) {
        return;
    }
    render_chain = engine::IntrusivePointer<engine::Entity>::retained(entity);
}

void ChainDevice::advance_render_chain(double distance) const {
    FinalRenderAdvanceChainMessage message(distance);
    render_chain->handle_message(&message);
}

ChainDevice::ChainDevice() : BwdOffFwdSwitchableDevice(DeviceSlot::first) {}

ChainDevice::~ChainDevice() = default;
}
