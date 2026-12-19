#include "engine/audio_only_av_stream.hpp"

#include "engine/av_stream.hpp"

namespace engine {
AudioOnlyAVStream::AudioOnlyAVStream() : AVStream(false) {}

bool AudioOnlyAVStream::has_video() const {
    return false;
}

bool AudioOnlyAVStream::has_audio() const {
    return true;
}

bool AudioOnlyAVStream::video_enabled() const {
    return false;
}

VideoFrame* AudioOnlyAVStream::video_frame() {
    return nullptr;
}

void AudioOnlyAVStream::release_video_frame(VideoFrame*) {}

void AudioOnlyAVStream::video_info(VideoInfo& info) {
    info = {};
}

NewFrameState AudioOnlyAVStream::take_new_video_frame() {
    return NewFrameState::none;
}

void AudioOnlyAVStream::update_video(float) {}
}
