#include "engine/texture_request.hpp"

#include "engine/engine_shutdown.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/lazy_texture.hpp"
#include "engine/texture_key.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

std::shared_ptr<LazyTexture> request_texture(std::shared_ptr<Texture> const* placeholder, FilePath const* path, PixelFormat format,
                                             TextureFlag const* flags, TextureLoadOptions const* options) {
    std::shared_ptr<LazyTexture> result;
    TextureKey key;
    key.file_request = true;
    key.placeholder = *placeholder;
    key.path.assign(*path);
    key.format = format;
    key.flags = *flags;
    if (options != nullptr) {
        key.options = *options;
    }
    auto& registry = weak_reference_registry();
    for (auto const& entry : registry) {
        auto const strong = entry.lock();
        if (strong.get() == nullptr) {
            continue;
        }
        if (key.equals(*strong->key)) {
            result = strong;
            break;
        }
    }
    if (result.get() != nullptr) {
        return result;
    }
    result = std::make_shared<LazyTexture>(key);
    registry.emplace_back(result);
    IntrusivePointer<BackgroundJob> job(new TextureLoadJob(&key, &result));
    pending_texture_jobs().push_back(job);
    job->enqueue(BackgroundJobPriority::relaxed);
    return result;
}

TextureLoadJob::TextureLoadJob(TextureKey const* source, std::shared_ptr<LazyTexture> const* request) : key(*source), lazy_texture(*request) {}

TextureLoadJob::~TextureLoadJob() = default;

void TextureLoadJob::run() {
    JobState job;
    if (key.file_request) {
        auto request_flags = key.flags;
        if (load_texture_levels(job, key.path, key.format, &request_flags, &key.options, false, levels, &source_bitmap, &flags)) {
            flags_defined = true;
        }
    }
}

}
