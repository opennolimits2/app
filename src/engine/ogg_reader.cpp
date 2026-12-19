#include "engine/ogg_av_stream.hpp"

#include "engine/renderer.hpp"
#include "engine/system.hpp"
#include "engine/y_cb_cr_buffer.hpp"
#include "engine/y_cb_cr_plane.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <ogg/ogg.h>
#include <theora/theoradec.h>
#include <vorbis/codec.h>

namespace engine {
struct OggReaderState {
    ogg_sync_state sync;
    ogg_stream_state theora_stream;
    ogg_stream_state vorbis_stream;
    th_comment theora_comment;
    th_info theora_info;
    th_setup_info* theora_setup;
    th_dec_ctx* theora_decoder;
    ::vorbis_info vorbis_info;
    ::vorbis_comment vorbis_comment;
    vorbis_dsp_state vorbis_dsp;
    ::vorbis_block vorbis_block;
    bool theora_stream_ready;
    bool vorbis_stream_ready;

    void feed_page(ogg_page& page);
    void feed_pages();
};

void OggReaderState::feed_page(ogg_page& page) {
    if (theora_stream_ready) {
        ogg_stream_pagein(&theora_stream, &page);
    }
    if (vorbis_stream_ready) {
        ogg_stream_pagein(&vorbis_stream, &page);
    }
}

void OggReaderState::feed_pages() {
    ogg_page page;
    while (ogg_sync_pageout(&sync, &page) > 0) {
        feed_page(page);
    }
}

namespace {
constexpr std::size_t READ_CHUNK_SIZE = 0x4000;

YCbCrBuffer converted_planes(th_img_plane const* planes) {
    YCbCrBuffer converted;
    for (std::size_t index = 0; index < converted.planes.size(); ++index) {
        auto const& plane = planes[index];
        converted.planes[index] = {.width = plane.width, .height = plane.height, .stride = plane.stride, .data = plane.data};
    }
    return converted;
}
}

OggReader::OggReader(File* source) : file(IntrusivePointer<File>::retained(source)), state(std::make_unique<OggReaderState>()) {}

void OggReader::reset() {
    ready = false;
    if (state->theora_decoder != nullptr) {
        th_decode_free(state->theora_decoder);
        state->theora_decoder = nullptr;
    }
    if (state->theora_setup != nullptr) {
        th_setup_free(state->theora_setup);
        state->theora_setup = nullptr;
    }
    if (state->theora_stream_ready) {
        ogg_stream_clear(&state->theora_stream);
        state->theora_stream_ready = false;
    }
    if (audio_synthesis_ready) {
        vorbis_block_clear(&state->vorbis_block);
        audio_synthesis_ready = false;
    }
    if (has_audio) {
        vorbis_dsp_clear(&state->vorbis_dsp);
        has_audio = false;
    }
    if (state->vorbis_stream_ready) {
        ogg_stream_clear(&state->vorbis_stream);
        state->vorbis_stream_ready = false;
    }
    if (state_initialized) {
        th_comment_clear(&state->theora_comment);
        th_info_clear(&state->theora_info);
        vorbis_comment_clear(&state->vorbis_comment);
        vorbis_info_clear(&state->vorbis_info);
        ogg_sync_clear(&state->sync);
        state_initialized = false;
    }
    if (file->is_opened_for_reading()) {
        file->close();
    }
    error = false;
    ready = false;
    waiting_for_keyframe = false;
    audio_finished = false;
    video_finished = false;
    frame_rate = 0;
    aspect_ratio = 0;
    picture_x = 0;
    picture_y = 0;
    picture_width = 0;
    picture_height = 0;
    frame_width = 0;
    frame_height = 0;
    audio_channels = 0;
    audio_frequency = 0;
    has_video = false;
}

OggReader::~OggReader() {
    reset();
}

std::size_t OggReader::pump() {
    auto* const buffer = ogg_sync_buffer(&state->sync, READ_CHUNK_SIZE);
    auto const count = file->read(buffer, 1, READ_CHUNK_SIZE);
    ogg_sync_wrote(&state->sync, static_cast<long>(static_cast<std::int32_t>(count)));
    return count;
}

bool OggReader::read_headers(bool decode_audio, bool decode_video) {
    reset();
    error = false;
    auto const fail = [this] {
        reset();
        error = true;
        return false;
    };
    if (!file->open_for_reading()) {
        return fail();
    }
    ogg_sync_init(&state->sync);
    vorbis_comment_init(&state->vorbis_comment);
    vorbis_info_init(&state->vorbis_info);
    th_comment_init(&state->theora_comment);
    th_info_init(&state->theora_info);
    state_initialized = true;
    std::int32_t theora_headers = 0;
    std::int32_t vorbis_headers = 0;
    ogg_page page;
    ogg_packet packet;
    ogg_stream_state probe;
    auto const read_first_page = [&] {
        while (true) {
            if (pump() == 0) {
                return false;
            }
            if (ogg_sync_pageout(&state->sync, &page) >= 1) {
                return true;
            }
        }
    };
    auto const next_page = [&] {
        if (ogg_sync_pageout(&state->sync, &page) > 0) {
            return true;
        }
        return read_first_page();
    };
    auto const adopt_stream = [&](ogg_stream_state& target, bool& ready_flag) {
        target = probe;
        ready_flag = true;
    };
    auto const probe_vorbis = [&] {
        if (vorbis_synthesis_headerin(&state->vorbis_info, &state->vorbis_comment, &packet) < 0) {
            ogg_stream_clear(&probe);
            return;
        }
        adopt_stream(state->vorbis_stream, state->vorbis_stream_ready);
        vorbis_headers = 1;
    };
    auto const open_probe = [&] {
        ogg_stream_init(&probe, ogg_page_serialno(&page));
        ogg_stream_pagein(&probe, &page);
        ogg_stream_packetout(&probe, &packet);
    };
    if (decode_video) {
        auto more_pages = read_first_page();
        while (more_pages) {
            if (ogg_page_bos(&page) == 0) {
                state->feed_page(page);
                break;
            }
            open_probe();
            if (theora_headers == 0 && th_decode_headerin(&state->theora_info, &state->theora_comment, &state->theora_setup, &packet) >= 0) {
                adopt_stream(state->theora_stream, state->theora_stream_ready);
                theora_headers = 1;
            } else if (!decode_audio || vorbis_headers != 0) {
                ogg_stream_clear(&probe);
            } else {
                probe_vorbis();
            }
            more_pages = next_page();
        }
    } else {
        auto more_pages = read_first_page();
        while (more_pages) {
            if (ogg_page_bos(&page) == 0) {
                state->feed_page(page);
                break;
            }
            open_probe();
            if (!decode_audio || vorbis_headers != 0) {
                ogg_stream_clear(&probe);
            } else {
                probe_vorbis();
            }
            more_pages = next_page();
        }
    }
    auto const complete_headers = [&](ogg_stream_state& stream, std::int32_t& count, auto&& decode_header) {
        while (count >= 1 && count <= 2) {
            auto const result = ogg_stream_packetout(&stream, &packet);
            if (result == 0) {
                return true;
            }
            if (result < 0 || decode_header() < 0) {
                return false;
            }
            ++count;
        }
        return true;
    };
    while (true) {
        auto const needs_headers = (theora_headers >= 1 && theora_headers <= 2) || (vorbis_headers >= 1 && vorbis_headers <= 2);
        if (!needs_headers) {
            if (theora_headers != 3 && vorbis_headers != 3) {
                return fail();
            }
            break;
        }
        auto const theora_complete = complete_headers(state->theora_stream, theora_headers, [&] {
            return th_decode_headerin(&state->theora_info, &state->theora_comment, &state->theora_setup, &packet);
        });
        if (!theora_complete) {
            return fail();
        }
        auto const vorbis_complete = complete_headers(state->vorbis_stream, vorbis_headers, [&] {
            return vorbis_synthesis_headerin(&state->vorbis_info, &state->vorbis_comment, &packet);
        });
        if (!vorbis_complete) {
            return fail();
        }
        if (ogg_sync_pageout(&state->sync, &page) >= 1) {
            state->feed_page(page);
            continue;
        }
        if (pump() == 0) {
            return fail();
        }
    }
    if (theora_headers == 3) {
        state->theora_decoder = th_decode_alloc(&state->theora_info, state->theora_setup);
        if (state->theora_decoder == nullptr || state->theora_info.fps_denominator == 0) {
            return fail();
        }
        frame_rate = static_cast<double>(state->theora_info.fps_numerator) / static_cast<double>(state->theora_info.fps_denominator);
        frame_width = static_cast<std::int32_t>(state->theora_info.frame_width);
        frame_height = static_cast<std::int32_t>(state->theora_info.frame_height);
        has_video = frame_width > 0 && frame_height > 0;
        picture_x = static_cast<std::int32_t>(state->theora_info.pic_x);
        picture_y = static_cast<std::int32_t>(state->theora_info.pic_y);
        picture_width = static_cast<std::int32_t>(state->theora_info.pic_width);
        picture_height = static_cast<std::int32_t>(state->theora_info.pic_height);
        aspect_ratio = 1.0;
        if (state->theora_info.aspect_denominator != 0 && state->theora_info.aspect_numerator != 0) {
            aspect_ratio =
                static_cast<double>(state->theora_info.aspect_numerator) / static_cast<double>(state->theora_info.aspect_denominator);
        }
        if (state->theora_setup != nullptr) {
            th_setup_free(state->theora_setup);
            state->theora_setup = nullptr;
        }
    }
    if (vorbis_headers == 3) {
        if (vorbis_synthesis_init(&state->vorbis_dsp, &state->vorbis_info) != 0) {
            return fail();
        }
        has_audio = true;
        vorbis_block_init(&state->vorbis_dsp, &state->vorbis_block);
        audio_synthesis_ready = true;
        audio_channels = state->vorbis_info.channels;
        audio_frequency = static_cast<std::int32_t>(std::clamp<long>(state->vorbis_info.rate, 0, std::numeric_limits<std::int32_t>::max()));
    }
    state->feed_pages();
    ready = true;
    return true;
}

std::int16_t* OggReader::write_pcm(float** pcm, std::int32_t channels, std::int32_t count, std::int16_t* samples) {
    if (channels < 1) {
        return samples;
    }
    for (std::int32_t index = 0; index < count; ++index) {
        for (std::int32_t channel = 0; channel < channels; ++channel) {
            auto const rounded = std::nearbyint(pcm[channel][index] * 32767.0f);
            *samples++ = static_cast<std::int16_t>(std::clamp(rounded, static_cast<float>(INT16_MIN), static_cast<float>(INT16_MAX)));
        }
    }
    return samples;
}

std::int32_t OggReader::count_video_frames() {
    if (file == nullptr) {
        return 0;
    }
    auto const cloned = file->clone();
    if (cloned == nullptr) {
        return 0;
    }
    OggReader scratch(cloned.get());
    std::int32_t count = 0;
    if (scratch.read_headers(false, true)) {
        while (true) {
            auto const status = scratch.read_video_frame(true, nullptr, nullptr);
            if (status == VideoFrameResult::failed) {
                count = -1;
                break;
            }
            if (status == VideoFrameResult::end_of_video) {
                break;
            }
            ++count;
        }
    }
    return count;
}

VideoFrameResult OggReader::read_video_frame(bool skip_output, YCbCrBuffer* output, StripeCallback const* stripe) {
    ogg_int64_t granule_position = -1;
    if (!ready || error || state->theora_decoder == nullptr) {
        return VideoFrameResult::failed;
    }
    if (skip_output) {
        waiting_for_keyframe = true;
    }
    ogg_packet packet;
    while (ogg_stream_packetout(&state->theora_stream, &packet) < 1) {
        if (file->end_of_file()) {
            video_finished = true;
            return VideoFrameResult::end_of_video;
        }
        pump();
        state->feed_pages();
        if (error) {
            return VideoFrameResult::failed;
        }
    }
    if (waiting_for_keyframe) {
        auto const keyframe = th_packet_iskeyframe(&packet);
        if (keyframe == 0) {
            return VideoFrameResult::skipped;
        }
        if (keyframe == 1) {
            if (skip_output) {
                return VideoFrameResult::skipped;
            }
            waiting_for_keyframe = false;
        }
    }
    int result = 0;
    if (stripe == nullptr) {
        result = th_decode_packetin(state->theora_decoder, &packet, &granule_position);
    } else {
        th_stripe_callback callback = {.ctx = const_cast<StripeCallback*>(stripe),
                                       .stripe_decoded = [](void* context, th_ycbcr_buffer buffer, int first_fragment_row, int end_fragment_row) {
                                           auto const copy = converted_planes(buffer);
                                           (*static_cast<StripeCallback const*>(context))(copy, first_fragment_row, end_fragment_row);
                                       }};
        th_decode_ctl(state->theora_decoder, TH_DECCTL_SET_STRIPE_CB, &callback, sizeof(callback));
        result = th_decode_packetin(state->theora_decoder, &packet, &granule_position);
        callback.stripe_decoded = nullptr;
        th_decode_ctl(state->theora_decoder, TH_DECCTL_SET_STRIPE_CB, &callback, sizeof(callback));
    }
    if (result == TH_DUPFRAME) {
        return VideoFrameResult::duplicated;
    }
    if (result != 0) {
        error = true;
        return VideoFrameResult::failed;
    }
    if (skip_output) {
        return VideoFrameResult::skipped;
    }
    th_ycbcr_buffer planes;
    if (th_decode_ycbcr_out(state->theora_decoder, planes) != 0) {
        error = true;
        return VideoFrameResult::failed;
    }
    if (output != nullptr) {
        *output = converted_planes(planes);
    }
    return VideoFrameResult::decoded;
}

std::int32_t OggReader::read_audio(std::int32_t count, std::int16_t* samples) {
    if (count < 0) {
        return -1;
    }
    if (count == 0) {
        return 0;
    }
    if (!ready || error || !has_audio) {
        return -1;
    }
    auto const fail = [](std::int32_t produced, bool& flag) {
        flag = true;
        return produced;
    };
    float** pcm = nullptr;
    auto const available = vorbis_synthesis_pcmout(&state->vorbis_dsp, &pcm);
    if (available < 0) {
        return fail(-1, error);
    }
    std::int32_t produced = 0;
    if (available != 0) {
        produced = std::min<std::int32_t>(available, count);
        if (samples != nullptr) {
            samples = write_pcm(pcm, audio_channels, produced, samples);
        }
        if (vorbis_synthesis_read(&state->vorbis_dsp, produced) != 0) {
            return fail(-1, error);
        }
    }
    auto remaining = count - produced;
    if (remaining < 1) {
        return produced;
    }
    ogg_packet packet;
    while (true) {
        while (ogg_stream_packetout(&state->vorbis_stream, &packet) < 1) {
            if (file->end_of_file()) {
                return fail(produced, audio_finished);
            }
            pump();
            state->feed_pages();
            if (remaining <= 0) {
                return produced;
            }
        }
        if (auto const result = vorbis_synthesis(&state->vorbis_block, &packet); result != 0) {
            return result == OV_ENOTAUDIO ? fail(produced, audio_finished) : fail(-1, error);
        }
        if (vorbis_synthesis_blockin(&state->vorbis_dsp, &state->vorbis_block) != 0) {
            return fail(-1, error);
        }
        while (true) {
            auto const decoded = vorbis_synthesis_pcmout(&state->vorbis_dsp, &pcm);
            if (decoded < 0) {
                return fail(-1, error);
            }
            if (decoded == 0) {
                break;
            }
            auto const taken = std::min<std::int32_t>(decoded, remaining);
            if (samples != nullptr) {
                samples = write_pcm(pcm, audio_channels, taken, samples);
            }
            if (vorbis_synthesis_read(&state->vorbis_dsp, taken) != 0) {
                return fail(-1, error);
            }
            produced += taken;
            remaining -= taken;
            if (remaining == 0) {
                return produced;
            }
        }
        if (remaining <= 0) {
            return produced;
        }
    }
}
}
