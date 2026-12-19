#pragma once

#include "engine/render_queue.hpp"
#include "engine/shader_flag.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct GameObject;

struct RenderQueueInstanceIterator {
    static constexpr std::size_t INSTANCE_ATTRIBUTE_FLOATS = 0x18;

    std::vector<std::unique_ptr<RenderQueueEntityBlock>>::const_iterator block;
    std::vector<std::unique_ptr<RenderQueueEntityBlock>>::const_iterator blocks_end;
    GameObject const* const* current = nullptr;
    GameObject const* const* end = nullptr;

    explicit RenderQueueInstanceIterator(RenderQueue const& queue);
    GameObject const* next_instance();
    void fill_instance_attributes(ShaderFlag shader_flags, void* data, std::uint64_t count);

private:
    static void write_world(GameObject const* object, float* values);
    static void write_inverse_world(GameObject const* object, float* values);
    static void write_fade(GameObject const* object, float* values, bool faded);
};
}
