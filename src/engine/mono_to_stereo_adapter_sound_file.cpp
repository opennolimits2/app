#include "engine/mono_to_stereo_adapter_sound_file.hpp"

#include "engine/sound_file.hpp"
#include "engine/sound_file_based_on_underlaying_sound_file.hpp"

namespace engine {
MonoToStereoAdapterSoundFile::MonoToStereoAdapterSoundFile(SoundFile* underlying) : SoundFileBasedOnUnderlayingSoundFile(underlying) {}

MonoToStereoAdapterSoundFile::~MonoToStereoAdapterSoundFile() = default;

IntrusivePointer<SoundFile> MonoToStereoAdapterSoundFile::clone() const {
    auto const cloned = underlaying->clone();
    return IntrusivePointer<SoundFile>{new MonoToStereoAdapterSoundFile(cloned.get())};
}

SoundFormat MonoToStereoAdapterSoundFile::format() const {
    auto format = underlaying->format();
    if (converting) {
        format.channels = 2;
    }
    return format;
}
}
