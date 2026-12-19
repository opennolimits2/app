#include "engine/sound_layer_impl.hpp"

#include "engine/static_sound_buffer_impl.hpp"

#include <algorithm>

namespace engine {
SoundBufferRecord const* SoundBufferRecords::find(openal::ALuint const* address) const {
    for (auto position = records.end(); position != records.begin();) {
        --position;
        if (position->address == address) {
            return &*position;
        }
    }
    return nullptr;
}

void SoundBufferRecords::add(openal::ALuint* address, bool created, StaticSoundBufferImpl const* buffer) {
    if (find(address) != nullptr) {
        return;
    }
    SoundBufferRecord record{.address = address, .created = created};
    if (buffer != nullptr) {
        record.data = buffer->data.get();
        record.frequency = buffer->frequency;
        record.format = buffer->format;
        record.size = buffer->size;
    }
    records.push_back(record);
}
}
