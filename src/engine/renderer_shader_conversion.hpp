#pragma once

#include "engine/file_path.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {

struct JobState;
struct Material;
struct Renderer;
struct ShaderCore;
struct RenderPass;
struct UniversalRenderProgram;
struct VertexAttributeArrays;
enum class RenderPath : std::uint8_t;
enum class RenderPassKind : std::uint32_t;

struct RenderPassOptions {
    RenderPath render_path{};
    bool depth_pass = false;
    bool shadows = false;
    bool fog = false;
    bool blended = false;
    bool skinning = false;
    bool multipass = false;
    bool lod_cutout_fade = false;
    bool diffuse_decal = false;
    std::array<std::byte, 0x7> unused{};

    bool variant_allowed(RenderPassKind pass, std::uint32_t shadow_variant, std::uint32_t fog_variant, std::uint32_t light_variant,
                         RenderPath program_render_path, std::uint32_t extended_options) const;
};

}
