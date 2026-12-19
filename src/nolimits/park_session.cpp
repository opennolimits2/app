#include "nolimits/park_session.hpp"

#include "engine/allege.hpp"
#include "engine/background_job.hpp"
#include "engine/engine_cache.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_light_state.hpp"
#include "engine/temp_memory.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/main.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_package.hpp"
#include "nolimits/scene_object_instance.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace nolimits {
namespace {
engine::IntrusivePointer<Park> current_park;
}

bool is_park_modified() {
    auto const* park = Park::instance();
    if (park == nullptr) {
        return false;
    }
    return park->modified;
}

void set_park_modified() {
    auto* park = Park::instance();
    if (park == nullptr || park->modified) {
        return;
    }
    park->modified = true;
    if (auto* renderer = engine::Renderer::instance(); renderer != nullptr) {
        renderer->set_boolean(engine::RendererBoolean::document_edited, true);
    }
}

void clear_park_modified() {
    if (auto* park = Park::instance(); park != nullptr) {
        park->modified = false;
    }
    if (auto* renderer = engine::Renderer::instance(); renderer != nullptr) {
        renderer->set_boolean(engine::RendererBoolean::document_edited, false);
    }
}

engine::FilePath park_file_path() {
    engine::FilePath path;
    if (auto const* park = Park::instance(); park != nullptr) {
        path.assign(park->file_path());
    }
    return path;
}

void show_park_title(engine::FilePath const& path, bool read_only) {
    auto* renderer = engine::Renderer::instance();
    if (renderer == nullptr) {
        return;
    }
    engine::FilePath name;
    std::string title;
    path.get_file_name(name.text);
    name.get_text(title);
    if (read_only) {
        title.append(" (ReadOnly)");
    }
    renderer->set_title_suffix(title.c_str());
}

Park* Park::instance() {
    return current_park.get();
}

void set_park(Park* park, bool rendered) {
    ASSERT(park != nullptr);
    if (Park::instance() != park) {
        auto retained_park = engine::IntrusivePointer<Park>::retained(park);
        if (auto* current = Park::instance(); current != nullptr && rendered_park == current) {
            current->detach_from_scene();
            rendered_park = nullptr;
            engine::set_render_scene(nullptr);
        }
        current_park = std::move(retained_park);
    }
    if (!rendered || rendered_park == park) {
        return;
    }
    if (auto* previous = rendered_park; previous != nullptr) {
        previous->detach_from_scene();
    }
    rendered_park = park;
    engine::set_render_scene(park);
    park->attach_to_scene();
}

void release_park() {
    if (auto* park = Park::instance(); park != nullptr) {
        if (rendered_park == park) {
            rendered_park = nullptr;
            engine::set_render_scene(nullptr);
            park = Park::instance();
        }
        park->destroying = true;
        current_park.reset();
    }
    if (park_package == nullptr) {
        return;
    }
    park_package->close();
    park_package.reset();
}

void unload_park(engine::JobState& job) {
    engine::finish_background_jobs(job, true);
    if (auto* editor = editor_instance.get(); editor != nullptr) {
        editor->detach_park();
    }
    release_park();
    if (auto* renderer = engine::Renderer::instance(); renderer != nullptr) {
        renderer->set_title_suffix("");
    }
    clear_park_modified();
    engine::release_unused_aligned_memory();
    engine::release_cached_resources();
}

void remove_global_texture(std::int32_t slot, std::shared_ptr<engine::Texture> const& texture) {
    if (texture == nullptr) {
        return;
    }
    if (static_cast<void const*>(engine::RendererLightState::instance().global_textures[static_cast<std::size_t>(slot)].get()) != texture.get()) {
        return;
    }
    engine::release_global_textures(slot, 1);
}

void set_rendered_park(Park* park) {
    auto* const current = rendered_park;
    if (current == park) {
        return;
    }
    if (current != nullptr) {
        current->detach_from_scene();
    }
    rendered_park = park;
    engine::set_render_scene(park);
    if (park != nullptr) {
        park->attach_to_scene();
    }
}
}
