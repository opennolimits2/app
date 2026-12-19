#include "engine/lazy_texture.hpp"

#include "engine/engine_shutdown.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/texture_key.hpp"

#include <atomic>
#include <memory>

namespace engine {
LazyTexture::LazyTexture(TextureKey const& source) : key(std::make_unique<TextureKey>(source)) {}

LazyTexture::~LazyTexture() {
    std::atomic_ref{weak_reference_prune_requested}.store(true, std::memory_order_release);
}

std::shared_ptr<Texture> const* LazyTexture::visible_texture() const {
    if (texture.get() == nullptr) {
        return &key->placeholder;
    }
    return &texture;
}

FilePath const* LazyTexture::path() const {
    return &key->path;
}

std::shared_ptr<Texture> LazyTexture::placeholder() const {
    return key->placeholder;
}
}
