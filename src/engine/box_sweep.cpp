#include "engine/bounding_volume.hpp"

namespace engine {

bool axis_interval_rejects(float* entry_time, float* exit_time, float low_limit, float high_limit, float low, float high, float speed,
                           float maximum_distance) {
    if (high < low_limit) {
        if (speed <= 0) {
            return true;
        }
        auto const inverse = 1.0f / speed;
        auto const entering = (low_limit - high) * inverse;
        if (entering > *entry_time) {
            *entry_time = entering;
        }
        if (*entry_time > maximum_distance) {
            return true;
        }
        auto const leaving = (high_limit - low) * inverse;
        if (leaving < *exit_time) {
            *exit_time = leaving;
        }
        return *entry_time > *exit_time;
    }
    if (high_limit < low) {
        if (speed >= 0) {
            return true;
        }
        auto const inverse = 1.0f / speed;
        auto const entering = (high_limit - low) * inverse;
        if (entering > *entry_time) {
            *entry_time = entering;
        }
        if (*entry_time > maximum_distance) {
            return true;
        }
        auto const leaving = (low_limit - high) * inverse;
        if (leaving < *exit_time) {
            *exit_time = leaving;
        }
        return *entry_time > *exit_time;
    }
    if (speed > 0) {
        auto const leaving = (high_limit - low) / speed;
        if (leaving < *exit_time) {
            *exit_time = leaving;
        }
        return *entry_time > *exit_time;
    }
    if (speed < 0) {
        auto const leaving = (low_limit - high) / speed;
        if (leaving < *exit_time) {
            *exit_time = leaving;
        }
        return *entry_time > *exit_time;
    }
    return false;
}

}
