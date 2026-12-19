#pragma once

#include "engine/entity.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
struct FilePath;
struct Texture;
struct WaterBumpComputeJob;
enum class NormalMapChannels : std::uint8_t;

struct ProceduralWaterBumpHelper {
    struct Impl : Entity {
        Impl();
        ~Impl() override;
        void tick(TickEntityData const* data) override;
        void create_water_bump_texture(std::int32_t size, bool converts_height_to_normals, FilePath const* path, float scale);

        std::shared_ptr<Texture> bump_texture;
        std::int32_t bump_size = 0;
        NormalMapChannels normal_map_channels{};
        bool compute_running = false;
        IntrusivePointer<WaterBumpComputeJob> compute_job;
        float* source_texels = nullptr;
        void* work_allocation = nullptr;
        void* work_buffer = nullptr;
        void const* pixels = nullptr;
        bool update_requested = false;
    };
};

}
