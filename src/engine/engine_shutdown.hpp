#pragma once

#include "engine/renderer.hpp"
#include "engine/shared_resource.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct LazyTexture;
struct VirtualRealityDevice;

using WeakReferenceList = std::vector<std::weak_ptr<void>>;

std::unique_ptr<VirtualRealityDevice>& engine_virtual_reality_device();
std::vector<std::weak_ptr<LazyTexture>>& weak_reference_registry();
inline std::unique_ptr<WeakReferenceList> engine_owned_instances;
std::shared_ptr<Texture const>& bound_light_texture();
inline bool weak_reference_prune_requested = false;

void deinitialize_engine();
void free_render_queue_entity_blocks();
void stop_transparent_processing();
void release_renderer_light_state();
}
