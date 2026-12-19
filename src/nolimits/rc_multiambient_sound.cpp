#include "nolimits/rc_sound.hpp"

#include "engine/sound_play_handle.hpp"
#include "nolimits/park.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <utility>

namespace nolimits {
void RCMultiambientSound::remove_expired_children() {
    auto* const layer = owner.get();
    layer->mutex.lock();
    auto index = children.size();
    while (index != 0) {
        --index;
        auto& element = children[index];
        if (!element.expired()) {
            continue;
        }
        element = std::move(children.back());
        children.pop_back();
    }
    layer->mutex.unlock();
}

RCMultiambientSound::RCMultiambientSound(std::shared_ptr<RCSoundLayer::Impl> const& owning_layer, engine::SoundPlayHandle* handle,
                                             engine::FilePath const* source_path, RCSoundOption const* options)
    : RCAbstractSound(options, owning_layer, handle, 0.0f), path(*source_path) {}
}
