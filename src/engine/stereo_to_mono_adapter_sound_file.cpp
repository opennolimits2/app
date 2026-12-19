#include "engine/stereo_to_mono_adapter_sound_file.hpp"

#include "engine/sound_file.hpp"
#include "engine/sound_file_based_on_underlaying_sound_file.hpp"

namespace engine {
StereoToMonoAdapterSoundFile::StereoToMonoAdapterSoundFile(SoundFile* underlying) : SoundFileBasedOnUnderlayingSoundFile(underlying) {}

StereoToMonoAdapterSoundFile::~StereoToMonoAdapterSoundFile() = default;

IntrusivePointer<SoundFile> StereoToMonoAdapterSoundFile::clone() const {
    auto const cloned = underlaying->clone();
    return IntrusivePointer<SoundFile>{new StereoToMonoAdapterSoundFile(cloned.get())};
}

SoundFormat StereoToMonoAdapterSoundFile::format() const {
    auto format = underlaying->format();
    if (converting) {
        format.channels = 1;
    }
    return format;
}
}
