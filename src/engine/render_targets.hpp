#pragma once

#include "engine/bitmap_size.hpp"
#include "engine/flags.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/main_view.hpp"
#include "engine/pixel_format.hpp"
#include "engine/ref_object.hpp"
#include "engine/render_buffer.hpp"
#include "engine/renderer.hpp"
#include "engine/smaa_manager.hpp"
#include "engine/texture.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
struct DynamicDraw;
struct JobState;
struct PostEffectFlags;
struct RefObject;
struct Shader;
struct TextureImageLevels;

inline std::int64_t render_buffer_memory = 0;
char const* render_texture_resource_class();
char const* render_buffer_resource_class();
char const* constant_color_resource_class();
char const* ambient_occlusion_kernel_resource_class();

enum class FrameBufferSlot : std::uint8_t {
    none = 0,
    depth = 1,
    color0 = 2,
    color1 = 3,
    color2 = 4,
    color3 = 5,
    color4 = 6,
};

enum class FrameBufferElementType : std::uint8_t {
    none = 0,
    texture = 1,
    render_buffer = 2,
};

struct FrameBufferElement {
    FrameBufferSlot slot = FrameBufferSlot::none;
    FrameBufferElementType type = FrameBufferElementType::none;
    std::shared_ptr<RenderBuffer> render_buffer;
    std::shared_ptr<Texture> texture;
};

struct PostEffectShaders {
    std::shared_ptr<Shader> dof_down;
    std::shared_ptr<Shader> dof_near_coc;
    std::shared_ptr<Shader> blur_3_pixel_2d;
    std::shared_ptr<Shader> blur_5_pixel_1d;
    std::shared_ptr<Shader> blur_7_pixel_1d;
    std::shared_ptr<Shader> blur_9_pixel_1d;
    std::shared_ptr<Shader> blur_11_pixel_1d;
    std::shared_ptr<Shader> blur_13_pixel_1d;
    std::shared_ptr<Shader> dof_final;
    std::shared_ptr<Shader> final;
    std::shared_ptr<Shader> sharpness;
    std::shared_ptr<Shader> bloom_down;
    std::shared_ptr<Shader> bloom_down_msaa_input;
    std::shared_ptr<Shader> bloom_final;
    std::shared_ptr<Shader> light_shafts;
    std::shared_ptr<Texture> light_shafts_texture;
};

enum class AmbientOcclusionOption : std::uint32_t {
    multisampled = 0x1,
    temporal_history = 0x2,
};

}

template <>
inline constexpr bool is_flag_enum<engine::AmbientOcclusionOption> = true;

namespace engine {

bool motion_vectors_supported();
inline std::array<std::array<float, 4>, 16> ambient_occlusion_kernel{};

std::unique_ptr<MainView> create_g_buffer(JobState& job, gui::Size size, gui::Size render_size, std::uint8_t msaa, std::uint16_t const* flags);
IntrusivePointer<FrameBuffer> build_frame_buffer(FrameBufferUsage usage, std::size_t count, FrameBufferElement const* elements);
std::shared_ptr<Texture> create_cube_render_texture(std::int32_t size, PixelFormat format, TextureFlag* flags);
std::shared_ptr<Texture> create_cube_render_texture_secondary(std::int32_t size, PixelFormat format, TextureFlag* flags);
std::shared_ptr<Texture> create_render_texture(gui::Size const* size, PixelFormat format, TextureFlag* flags, std::uint8_t msaa);
std::shared_ptr<Texture> create_shared_render_texture(PixelFormat format, gui::Size const* size, TextureFlag* flags, std::int32_t slot,
                                                      std::uint8_t msaa);
std::shared_ptr<RenderBuffer> create_shared_render_buffer(PixelFormat format, bool srgb, gui::Size const* size, std::int32_t slot,
                                                          std::uint8_t msaa);
std::shared_ptr<Texture> create_constant_color_texture(std::uint32_t color, bool check_alpha);

inline bool is_multisample(std::uint8_t msaa) {
    return msaa >= 1 && msaa <= 254;
}
}
