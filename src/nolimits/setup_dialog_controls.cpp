#include "nolimits/setup_dialog.hpp"

#include "engine/sound_layer.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/play_view.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace nolimits {

void list_sound_devices(std::vector<std::string>* devices) {
    devices->clear();
    auto* const layer = engine::SoundLayer::instance();
    if (sound_device_overridden) {
        if (layer != nullptr) {
            if (!layer->name().empty()) {
                devices->push_back(layer->name());
            }
        }
    } else if (layer != nullptr) {
        layer->device_names(*devices);
    }
    if (devices->empty()) {
        devices->push_back(DEFAULT_SOUND_DEVICE);
    }
    std::sort(devices->begin(), devices->end());
}

}
