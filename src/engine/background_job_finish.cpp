#include "engine/background_job.hpp"

#include "engine/engine_shutdown.hpp"
#include "engine/fatal_error.hpp"
#include "engine/render_targets.hpp"
#include "engine/texture_load_job.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace engine {

void finish_texture_load_job(BackgroundJob* job, JobState*) {
    auto* const load_job = static_cast<TextureLoadJob*>(job);
    if (load_job->lazy_texture == nullptr) {
        return;
    }
    std::shared_ptr<Texture> created;
    if (load_job->flags_defined) {
        auto const flags = load_job->flags;
        created = load_job->levels.create_texture(&flags, 0);
    }
    if (created != nullptr) {
        load_job->lazy_texture->texture = std::move(created);
    } else {
        load_job->lazy_texture->load_failed = true;
    }
    load_job->key.placeholder.reset();
    load_job->lazy_texture.reset();
}

void release_pending_texture_job_at(std::size_t index) {
    auto& jobs = pending_texture_jobs();
    auto const position = jobs.begin() + static_cast<std::ptrdiff_t>(index);
    std::rotate(position, position + 1, jobs.end());
    auto const removed = std::move(jobs.back());
    jobs.pop_back();
}

void prune_expired_weak_references(bool force) {
    auto const requested = std::atomic_ref{weak_reference_prune_requested}.exchange(false, std::memory_order_acq_rel);
    if (!requested && !force) {
        return;
    }
    auto& references = weak_reference_registry();
    for (auto index = references.size(); index != 0; --index) {
        if (references[index - 1].lock() != nullptr) {
            continue;
        }
        if (index != references.size()) {
            references[index - 1] = std::move(references.back());
        }
        references.pop_back();
    }
}

std::vector<std::weak_ptr<LazyTexture>>& weak_reference_registry() {
    static std::vector<std::weak_ptr<LazyTexture>> registry;
    return registry;
}

}
