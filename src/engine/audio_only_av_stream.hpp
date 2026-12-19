#pragma once

#include "engine/av_stream.hpp"

namespace engine {
struct VideoFrame;

struct AudioOnlyAVStream : AVStream {
    AudioOnlyAVStream();

    bool has_video() const override;
    bool has_audio() const override;
    bool video_enabled() const override;
    VideoFrame* video_frame() override;
    void release_video_frame(VideoFrame* frame) override;
    void video_info(VideoInfo& info) override;
    NewFrameState take_new_video_frame() override;
    void update_video(float time_step) override;
};
}
