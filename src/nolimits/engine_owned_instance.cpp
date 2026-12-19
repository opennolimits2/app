#include "nolimits/engine_owned_instance.hpp"

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/engine.hpp"
#include "engine/graph_tools.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/renderer.hpp"
#include "nolimits/engine_owned_part.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_render_view.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr float BOUNDS_MARGIN = 0x1p-22f;
constexpr std::uint32_t RECENT_FRAME_LIMIT = 2;
}

void update_engine_owned_object(std::vector<std::weak_ptr<void>> const& entries, float seconds) {
    for (auto& entry : entries) {
        auto const owned = entry.lock();
        if (owned == nullptr) {
            continue;
        }
        auto* const instance = static_cast<EngineOwnedInstance*>(owned.get());
        if (instance == nullptr) {
            continue;
        }
        instance->axis_aligned_bounds = {};
        instance->bounds_test_enabled = false;
        if (instance->visible == 0) {
            continue;
        }
        auto const emits_particles = instance->emits_particles;
        if (emits_particles && instance->update_requires_recent_frame && engine::rendered_frame_count() - instance->last_frame > RECENT_FRAME_LIMIT) {
            continue;
        }
        for (auto* element = instance->first_element; element != nullptr; element = element->next) {
            engine::Vector3<float> minimum;
            engine::Vector3<float> maximum;
            auto included = false;
            auto* particle = element->particle_list.next;
            while (particle != nullptr) {
                auto* const next = particle->next;
                if (particle->update_engine_owned_particle(seconds, element)) {
                    engine::GraphTools::include_in_bounds(particle->position, !included, minimum, maximum, BOUNDS_MARGIN);
                    included = true;
                }
                particle = next;
            }
            if (emits_particles && element->emission_rate > 0.0f) {
                element->emission_timer = element->emission_timer + seconds;
                if (element->emission_timer >= element->emission_interval) {
                    if (element->emission_count == 0) {
                        auto timer = element->emission_timer;
                        auto const interval = element->emission_interval;
                        do {
                            timer = timer - interval;
                        } while (timer >= interval);
                        element->emission_timer = timer;
                    } else {
                        do {
                            element->emission_timer = element->emission_timer - element->emission_interval;
                            std::uint32_t index = 0;
                            do {
                                auto* const spawned = spawn_engine_owned_particle(element, index);
                                ++index;
                                if (spawned == nullptr || spawned->age < 0.0f) {
                                    continue;
                                }
                                auto const timer = element->emission_timer;
                                auto const step = timer > seconds ? seconds : timer;
                                if (!(step > 0.0f)) {
                                    continue;
                                }
                                if (!spawned->update_engine_owned_particle(step, element)) {
                                    continue;
                                }
                                engine::GraphTools::include_in_bounds(spawned->position, !included, minimum, maximum, BOUNDS_MARGIN);
                                included = true;
                            } while (index < element->emission_count);
                        } while (element->emission_timer >= element->emission_interval);
                    }
                }
            }
            if (!included) {
                continue;
            }
            engine::AxisAlignedBoundingBox bounds;
            bounds.set_from_minimum_and_maximum(minimum, maximum);
            if (!instance->bounds_test_enabled) {
                instance->bounds_test_enabled = true;
                instance->axis_aligned_bounds = bounds;
            } else {
                instance->axis_aligned_bounds.merge(bounds);
            }
        }
    }
}

namespace {
constexpr std::int32_t PARTICLES_PER_BLOCK = 0x32;
}

EngineOwnedParticle* EngineOwnedParticlePool::acquire_particle() {
    if (free_list.next != nullptr) {
        auto* const free_particle = free_list.next;
        free_particle->slot_initialized = {};
        return free_particle;
    }
    auto block = std::make_unique<EngineOwnedParticle[]>(PARTICLES_PER_BLOCK);
    for (std::int32_t index = 0; index != PARTICLES_PER_BLOCK; ++index) {
        auto* const particle = &block[static_cast<std::size_t>(index)];
        particle->pool = &free_list;
        auto* const previous = particle->previous;
        if (previous != nullptr) {
            previous->next = particle->next;
        }
        auto* const following = particle->next;
        if (following != nullptr) {
            following->previous = previous;
        }
        particle->previous = &free_list;
        particle->next = nullptr;
        particle->next = free_list.next;
        if (free_list.next != nullptr) {
            free_list.next->previous = particle;
        }
        free_list.next = particle;
    }
    blocks.push_back(std::move(block));
    free_list.next->slot_initialized = {};
    return free_list.next;
}
}
