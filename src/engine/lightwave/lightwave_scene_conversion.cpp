#include "engine/lightwave/lightwave_scene_conversion.hpp"

#include "engine/file_system.hpp"
#include "engine/light.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <vector>

namespace engine::lightwave {

void collect_keyed_values(void*, Envelope_LWS3 const* first, Envelope_LWS3 const* second, Envelope_LWS3 const* third,
                          std::vector<Vector3<float>>* values, std::vector<double>* times) {
    values->clear();
    times->clear();
    if (first != nullptr) {
        for (std::uint64_t index = 0; index != first->key_total(); ++index) {
            times->push_back(first->keys[index].time);
        }
    }
    for (auto const* envelope : {second, third}) {
        if (envelope == nullptr) {
            continue;
        }
        for (std::uint64_t index = 0; index != envelope->key_total(); ++index) {
            auto const time = envelope->keys[index].time;
            if (std::find(times->begin(), times->end(), time) == times->end()) {
                times->push_back(time);
            }
        }
    }
    std::sort(times->begin(), times->end());
    values->reserve(times->size());
    for (auto const time : *times) {
        Vector3<float> value;
        if (first != nullptr) {
            value.x = static_cast<float>(first->value(time));
        }
        if (second != nullptr) {
            value.y = static_cast<float>(second->value(time));
        }
        if (third != nullptr) {
            value.z = static_cast<float>(third->value(time));
        }
        values->push_back(value);
    }
}
}
