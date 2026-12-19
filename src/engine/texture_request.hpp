#pragma once

#include "engine/background_job.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/lazy_texture.hpp"
#include "engine/pixel_format.hpp"
#include "engine/texture.hpp"
#include "engine/texture_image_levels.hpp"
#include "engine/texture_key.hpp"
#include "engine/texture_load_options.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct TextureLoadJob : BackgroundJob {
    TextureKey key;
    std::shared_ptr<LazyTexture> lazy_texture;
    TextureImageLevels levels;
    IntrusivePointer<RefObject> source_bitmap;
    TextureFlag flags = {};
    bool flags_defined = false;

    TextureLoadJob(TextureKey const* source, std::shared_ptr<LazyTexture> const* request);
    ~TextureLoadJob() override;
    void run() override;
};

std::shared_ptr<LazyTexture> request_texture(std::shared_ptr<Texture> const* placeholder, FilePath const* path, PixelFormat format,
                                             TextureFlag const* flags, TextureLoadOptions const* options);
}
