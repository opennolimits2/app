#pragma once

#include "engine/background_job.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/texture.hpp"
#include "engine/texture_key.hpp"

#include <cstdint>
#include <memory>

namespace engine {
struct LazyTexture {
    std::shared_ptr<Texture> texture;
    std::unique_ptr<TextureKey> key;
    bool load_failed = false;

    explicit LazyTexture(TextureKey const& source);
    LazyTexture(LazyTexture const&) = delete;
    LazyTexture& operator=(LazyTexture const&) = delete;
    ~LazyTexture();
    std::shared_ptr<Texture> const* visible_texture() const;
    FilePath const* path() const;
    std::shared_ptr<Texture> placeholder() const;
};
}
