#pragma once

#include "engine/background_job.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/pixel_format.hpp"
#include "engine/texture.hpp"
#include "engine/texture_load_options.hpp"

#include <cstdint>
#include <memory>

namespace engine {
struct TextureKey {
    std::shared_ptr<Texture> placeholder;
    FilePath path;
    TextureFlag flags = {};
    TextureLoadOptions options = default_texture_load_options;
    PixelFormat format = PixelFormat::none;
    bool file_request = false;

    bool equals(TextureKey const& other) const;
};
}
