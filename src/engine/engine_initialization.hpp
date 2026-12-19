#pragma once

#include "engine/engine_init_parameters.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/thread.hpp"
#include "engine/vector.hpp"

#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace engine {
struct EntityWithStateBit;
struct Octree;
struct PerspectiveShadowMapManager;
struct TimeService;

struct WorldBounds {
    Vector3<float> minimum;
    Vector3<float> maximum;
};

struct ParallelTransparentProcessing {
    RefObject* render_scene = nullptr;
    std::array<std::weak_ptr<void>, 0x100> slots;
    std::unique_ptr<Thread> thread;
};

struct TransparentProcessingEntry {
    IntrusivePointer<RefObject> object;
};

struct TransparentProcessingQueues {
    std::vector<TransparentProcessingEntry> pending;
    std::vector<TransparentProcessingEntry> processing;
    std::array<double, 8> test_parameters = {};
};

inline std::unique_ptr<ParallelTransparentProcessing> parallel_transparent_processing;
void set_render_scene(RefObject* scene);
RefObject* get_render_scene();
TransparentProcessingQueues& transparent_processing_queues();
TimeService& engine_time();
WorldBounds& world_bounds();
inline float minimum_octree_node_extent = 0.0f;

}
