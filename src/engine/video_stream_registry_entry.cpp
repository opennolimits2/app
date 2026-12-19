#include "engine/video_stream.hpp"

#include "engine/ogg_av_stream.hpp"
#include "engine/partial_texture.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer_context.hpp"
#include "engine/texture.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
VideoStreamRegistryEntry::~VideoStreamRegistryEntry() {
    reset();
}

void VideoStreamRegistryEntry::reset() {
    textures[0].reset();
    textures[1].reset();
    textures[2].reset();
    stream = nullptr;
    texture_mode = VideoTextureMode::luma_and_two_chroma;
    removed = false;
    playing = false;
    finished = false;
}

namespace {
constexpr std::uint8_t NEUTRAL_CHROMA = 0x80;
}

void VideoStreamRegistryEntry::upload_blank_planar_frame(RendererContext* context, VideoTextureMode stream_texture_mode) {
    if (stream_texture_mode == VideoTextureMode::luma_and_two_chroma) {
        for (std::size_t index = 0; index < textures.size(); ++index) {
            auto* const texture = textures[index].get();
            if (texture == nullptr) {
                continue;
            }
            auto const width = texture->size.width;
            upload_blank_plane(context, texture, static_cast<std::size_t>(static_cast<std::int64_t>(texture->size.height) * width),
                               index == 0 ? 0x00 : NEUTRAL_CHROMA, width);
        }
        return;
    }
    if (auto* const texture = textures[0].get(); texture != nullptr) {
        auto const width = texture->size.width;
        upload_blank_plane(context, texture, static_cast<std::size_t>(static_cast<std::int64_t>(texture->size.height) * width), 0x00, width);
    }
    auto* const texture = textures[1].get();
    if (texture == nullptr) {
        return;
    }
    auto const width = texture->size.width;
    auto const pixel_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(texture->size.height) * static_cast<std::uint32_t>(width));
    upload_blank_plane(context, texture, static_cast<std::size_t>(static_cast<std::int64_t>(pixel_count) * 2), NEUTRAL_CHROMA, width * 2);
}
}
