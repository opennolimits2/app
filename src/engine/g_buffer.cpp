#include "engine/ambient_occlusion_helper.hpp"

#include "engine/allege.hpp"
#include "engine/engine_option.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/job_state.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_buffer.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/texture.hpp"
#include "engine/texture_image.hpp"
#include "engine/texture_image_levels.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <utility>

namespace engine {

namespace {

constexpr TextureFlag point_filter_flag = TextureFlag::point_filter;
constexpr TextureFlag clamp_flags = clamped_texture_flags;
constexpr TextureFlag render_target_flag = TextureFlag::render_target;
constexpr TextureFlag srgb_flag = TextureFlag::srgb;
constexpr TextureFlag multisample_flag = TextureFlag::multisample;

constexpr std::uint16_t shared_depth_buffer_view_flag = 0x2;
constexpr std::uint16_t shared_depth_textures_view_flag = 0x4;
constexpr std::uint16_t without_ambient_occlusion_view_flag = 0x8;
constexpr std::uint16_t shared_color_textures_view_flag = 0x10;
constexpr std::uint16_t filtered_linear_depth_view_flag = 0x20;
constexpr std::uint16_t temporal_emission_view_flag = 0x40;
constexpr std::uint16_t temporal_history_view_flag = 0x80;

constexpr std::int32_t NORMAL_SLOT = 1;
constexpr std::int32_t MATERIAL_SLOT = 2;
constexpr std::int32_t ALBEDO_SLOT = 3;
constexpr std::int32_t LINEAR_DEPTH_SLOT = 4;
constexpr std::int32_t PREVIOUS_LINEAR_DEPTH_SLOT = 5;
constexpr std::int32_t DEPTH_BUFFER_SLOT = 0;

constexpr std::size_t DEFERRED_ELEMENT_COUNT = 6;
constexpr std::size_t HEAD_MOUNTED_TEMPORAL_EMISSION_COUNT = 3;
constexpr std::size_t TEMPORAL_EMISSION_COUNT = 2;
constexpr std::uint8_t HEAD_MOUNTED_TEMPORAL_EMISSION_INDEX = 2;
constexpr std::uint32_t FLOAT_COLOR_FALLBACK_VALUE = 0x477fe000;
constexpr std::uint64_t FLOAT_COLOR_FALLBACK_DATA_SIZE = 4;

struct DeferredFormats {
    PixelFormat color_format = PixelFormat::none;
    PixelFormat emission_format = PixelFormat::none;
    std::uint8_t compact_formats = 0;
};

struct GBufferBuild {
    JobState& job;
    MainView* view = nullptr;
    gui::Size size;
    std::uint8_t msaa = 0;
    std::uint16_t const* flags = nullptr;
    std::uint16_t initial_flags = 0;
    bool multisampled = false;
    PixelFormat motion_vector_format = PixelFormat::none;
    std::uint8_t motion_vectors_supported = 0;
    MrtSrgbWriteBehaviour mrt_srgb_write_behaviour = MrtSrgbWriteBehaviour::unknown;
    DeferredFormats formats;
    std::shared_ptr<RenderBuffer> color_buffer;
    std::shared_ptr<RenderBuffer> depth_buffer;
    std::unique_ptr<AmbientOcclusionHelper> ambient_occlusion;
};

std::shared_ptr<Texture> created_texture(PixelFormat format, gui::Size const& size, TextureFlag flags, std::uint8_t msaa) {
    TextureImageLevels levels(size.width, size.height, format);
    auto const texture_flags = flags;
    auto texture = levels.create_texture(&texture_flags, msaa);
    return texture;
}

std::shared_ptr<Texture> created_color_texture(GBufferBuild const& build, PixelFormat format, TextureFlag flags, std::int32_t slot, bool shared) {
    auto texture_flags = flags;
    if (shared) {
        return create_shared_render_texture(format, &build.size, &texture_flags, slot, build.msaa);
    }
    return create_render_texture(&build.size, format, &texture_flags, build.msaa);
}

FrameBufferElement texture_element(FrameBufferSlot slot, std::shared_ptr<Texture> const& texture) {
    return {.slot = slot, .type = FrameBufferElementType::texture, .render_buffer = {}, .texture = texture};
}

FrameBufferElement render_buffer_element(FrameBufferSlot slot, std::shared_ptr<RenderBuffer> const& render_buffer) {
    return {.slot = slot, .type = FrameBufferElementType::render_buffer, .render_buffer = render_buffer, .texture = {}};
}

bool report_missing(GBufferBuild& build, void const* object, char const* message) {
    if (object != nullptr) {
        return true;
    }
    build.job.add_error(message);
    return false;
}

DeferredFormats deferred_formats(Renderer* renderer) {
    auto const rgb10a2 = renderer->get_boolean(RendererBoolean::rgb10a2_render_targets);
    auto const compact = renderer->get_boolean(RendererBoolean::compact_deferred_formats);
    if (compact) {
        return {.color_format = PixelFormat::rgba8, .emission_format = rgb10a2 ? PixelFormat::rgb10a2 : PixelFormat::rgba8, .compact_formats = 1};
    }
    ASSERT(RenderOptions::instance().deferred_normal_format == PixelFormat::rgba16_float);
    return {.color_format = RenderOptions::instance().deferred_normal_format, .emission_format = PixelFormat::rgba16_float, .compact_formats = 0};
}

void query_motion_vector_support(GBufferBuild& build) {
    auto* const renderer = Renderer::instance();
    if (renderer == nullptr) {
        return;
    }
    std::int32_t attachments = 0;
    renderer->get_integer(RendererInteger::maximum_color_attachments, &attachments);
    if (attachments < 5) {
        return;
    }
    build.motion_vectors_supported = static_cast<std::uint8_t>(renderer->get_boolean(RendererBoolean::compact_deferred_formats));
    build.motion_vector_format = build.motion_vectors_supported != 0 ? PixelFormat::rg16_float : PixelFormat::none;
}

bool create_scene_color(GBufferBuild& build, TextureFlag flags) {
    build.view->scene_color_texture = created_texture(PixelFormat::rgba16_float, build.size, flags, build.msaa);
    if (!report_missing(build, build.view->scene_color_texture.get(), "Failed to create render target texture")) {
        return false;
    }
    if (!RenderOptions::instance().separate_emission) {
        return true;
    }
    build.view->emission_texture = created_texture(build.formats.emission_format, build.size, flags, build.msaa);
    return report_missing(build, build.view->emission_texture.get(), "Failed to create render target texture");
}

bool create_temporal_emission_target(GBufferBuild& build, TemporalEmissionTarget& target) {
    target.contents_defined = false;
    target.frame_buffer.reset();
    target.texture.reset();
    target.texture = created_texture(PixelFormat::rgba16_float, build.size, render_target_flag | clamp_flags, 0);
    if (!report_missing(build, target.texture.get(), "Failed to create render target texture")) {
        return false;
    }
    auto const element = texture_element(FrameBufferSlot::color0, target.texture);
    target.frame_buffer = build_frame_buffer(FrameBufferUsage::temporal_emission, 1, &element);
    return report_missing(build, target.frame_buffer.get(), "Failed to create temporal emission frame buffer");
}

bool create_temporal_emission(GBufferBuild& build) {
    if ((build.initial_flags & temporal_emission_view_flag) == 0) {
        return true;
    }
    auto const head_mounted = head_mounted_display() != nullptr;
    auto const count = head_mounted ? HEAD_MOUNTED_TEMPORAL_EMISSION_COUNT : TEMPORAL_EMISSION_COUNT;
    for (std::size_t index = 0; index < count; ++index) {
        if (!create_temporal_emission_target(build, build.view->temporal_emission_targets[index])) {
            return false;
        }
    }
    build.view->temporal_emission_indices[0] = 0;
    build.view->temporal_emission_indices[1] = 1;
    if (head_mounted) {
        build.view->temporal_emission_indices[2] = HEAD_MOUNTED_TEMPORAL_EMISSION_INDEX;
    }
    return true;
}

bool create_depth_buffer(GBufferBuild& build) {
    if ((*build.flags & shared_depth_buffer_view_flag) == 0) {
        build.depth_buffer = Renderer::instance()->create_render_buffer(PixelFormat::depth24_stencil8, false, &build.size, build.msaa);
    } else {
        build.depth_buffer = create_shared_render_buffer(PixelFormat::depth24_stencil8, false, &build.size, DEPTH_BUFFER_SLOT, build.msaa);
    }
    return report_missing(build, build.depth_buffer.get(), "Error while creating renderbuffer object");
}

TextureFlag material_flags(GBufferBuild const& build, TextureFlag geometry_flags) {
    if (build.mrt_srgb_write_behaviour == MrtSrgbWriteBehaviour::off_above_first) {
        return geometry_flags;
    }
    return build.formats.compact_formats != 0 ? geometry_flags | srgb_flag : geometry_flags;
}

bool create_geometry_textures(GBufferBuild& build, TextureFlag geometry_flags) {
    auto normal_flags = geometry_flags;
    build.view->normal_texture = create_shared_render_texture(RenderOptions::instance().deferred_normal_format, &build.size, &normal_flags, NORMAL_SLOT, build.msaa);
    if (!report_missing(build, build.view->normal_texture.get(), "Failed to create render target texture")) {
        return false;
    }
    auto const flags = material_flags(build, geometry_flags);
    if ((build.initial_flags & shared_color_textures_view_flag) == 0) {
        build.view->material_texture = created_texture(build.formats.color_format, build.size, flags | render_target_flag, build.msaa);
    } else {
        auto texture_flags = flags;
        build.view->material_texture = create_shared_render_texture(build.formats.color_format, &build.size, &texture_flags, MATERIAL_SLOT, build.msaa);
    }
    return report_missing(build, build.view->material_texture.get(), "Failed to create render target texture");
}

bool create_motion_vectors(GBufferBuild& build, TextureFlag geometry_flags) {
    if (build.motion_vectors_supported != 0) {
        auto texture_flags = geometry_flags;
        build.view->motion_vector_texture = create_render_texture(&build.size, build.motion_vector_format, &texture_flags, build.msaa);
        if (!report_missing(build, build.view->motion_vector_texture.get(), "Failed to create render target texture")) {
            return false;
        }
    } else if (build.view->motion_vector_texture == nullptr) {
        return true;
    }
    std::array const elements = {texture_element(FrameBufferSlot::color0, build.view->motion_vector_texture),
                                 render_buffer_element(FrameBufferSlot::depth, build.depth_buffer)};
    build.view->motion_vector_frame_buffer = build_frame_buffer(FrameBufferUsage::motion_vectors, elements.size(), elements.data());
    return report_missing(build, build.view->motion_vector_frame_buffer.get(), "Failed to create compute motion vecs frame buffer");
}

TextureFlag albedo_flags(GBufferBuild const& build) {
    auto const linear = build.formats.compact_formats != 0 ? srgb_flag | clamp_flags : clamp_flags;
    auto const flags = build.mrt_srgb_write_behaviour == MrtSrgbWriteBehaviour::same_as_first ? linear : srgb_flag | clamp_flags;
    return build.multisampled ? flags | point_filter_flag : flags;
}

bool create_albedo(GBufferBuild& build) {
    auto const shared = (build.initial_flags & shared_color_textures_view_flag) != 0;
    build.view->albedo_texture = created_color_texture(build, build.formats.color_format, albedo_flags(build), ALBEDO_SLOT, shared);
    return report_missing(build, build.view->albedo_texture.get(), "Failed to create render target texture");
}

FrameBufferElement forward_color_element(GBufferBuild const& build) {
    if (build.color_buffer != nullptr) {
        return render_buffer_element(FrameBufferSlot::color0, build.color_buffer);
    }
    return texture_element(FrameBufferSlot::color0, build.view->scene_color_texture);
}

bool create_forward_frame_buffer(GBufferBuild& build) {
    std::array const elements = {forward_color_element(build), render_buffer_element(FrameBufferSlot::depth, build.depth_buffer)};
    build.view->forward_frame_buffer = build_frame_buffer(FrameBufferUsage::forward, elements.size(), elements.data());
    return report_missing(build, build.view->forward_frame_buffer.get(), "Failed to create forward frame buffer");
}

FrameBufferElement emission_element(GBufferBuild const& build) {
    if (RenderOptions::instance().separate_emission) {
        return texture_element(FrameBufferSlot::color1, build.view->emission_texture);
    }
    if (build.color_buffer != nullptr) {
        return render_buffer_element(FrameBufferSlot::color1, build.color_buffer);
    }
    return texture_element(FrameBufferSlot::color1, build.view->scene_color_texture);
}

bool create_deferred_frame_buffer(GBufferBuild& build) {
    std::array<FrameBufferElement, DEFERRED_ELEMENT_COUNT> elements{};
    std::size_t count = 0;
    elements[count++] = texture_element(FrameBufferSlot::color0, build.view->albedo_texture);
    elements[count++] = emission_element(build);
    elements[count++] = texture_element(FrameBufferSlot::color2, build.view->normal_texture);
    elements[count++] = texture_element(FrameBufferSlot::color3, build.view->material_texture);
    if (build.view->motion_vector_texture != nullptr) {
        elements[count++] = texture_element(FrameBufferSlot::color4, build.view->motion_vector_texture);
    }
    elements[count++] = render_buffer_element(FrameBufferSlot::depth, build.depth_buffer);
    build.view->deferred_frame_buffer = build_frame_buffer(FrameBufferUsage::deferred, count, elements.data());
    if (!report_missing(build, build.view->deferred_frame_buffer.get(), "Failed to create deferred frame buffer")) {
        return false;
    }
    std::array const decal_elements = {texture_element(FrameBufferSlot::color0, build.view->albedo_texture),
                                       render_buffer_element(FrameBufferSlot::depth, build.depth_buffer)};
    build.view->diffuse_decal_frame_buffer = build_frame_buffer(FrameBufferUsage::diffuse_decal, decal_elements.size(), decal_elements.data());
    return report_missing(build, build.view->diffuse_decal_frame_buffer.get(), "Failed to create diffuse decal frame buffer");
}

std::shared_ptr<Texture> created_depth_texture(GBufferBuild const& build, TextureFlag flags, std::int32_t slot, std::uint8_t msaa) {
    auto texture_flags = flags;
    if ((*build.flags & shared_depth_textures_view_flag) == 0) {
        return create_render_texture(&build.size, PixelFormat::r32_float, &texture_flags, msaa);
    }
    return create_shared_render_texture(PixelFormat::r32_float, &build.size, &texture_flags, slot, msaa);
}

bool create_depth_copy_frame_buffer(GBufferBuild& build, IntrusivePointer<FrameBuffer>& frame_buffer, std::shared_ptr<Texture> const& texture) {
    auto const element = texture_element(FrameBufferSlot::color0, texture);
    frame_buffer = build_frame_buffer(FrameBufferUsage::depth_copy, 1, &element);
    return report_missing(build, frame_buffer.get(), "Failed to create depth pass frame buffer");
}

bool create_linear_depth(GBufferBuild& build) {
    auto const filtered = (*build.flags & filtered_linear_depth_view_flag) != 0;
    auto const flags = build.multisampled ? multisample_flag | clamp_flags | point_filter_flag : (filtered ? clamp_flags : clamp_flags | point_filter_flag);
    build.view->linear_depth_texture = created_depth_texture(build, flags, LINEAR_DEPTH_SLOT, build.msaa);
    if (!report_missing(build, build.view->linear_depth_texture.get(), "Failed to create render target texture")) {
        return false;
    }
    if (build.msaa == 0) {
        build.view->resolved_linear_depth_texture = build.view->linear_depth_texture;
    } else {
        auto const resolved_filtered = (*build.flags & filtered_linear_depth_view_flag) != 0;
        auto const resolved_flags = resolved_filtered ? render_target_flag | clamp_flags : render_target_flag | clamp_flags | point_filter_flag;
        build.view->resolved_linear_depth_texture = created_depth_texture(build, resolved_flags, LINEAR_DEPTH_SLOT, 0);
        if (!report_missing(build, build.view->resolved_linear_depth_texture.get(), "Failed to create render target texture")) {
            return false;
        }
        if (!create_depth_copy_frame_buffer(build, build.view->resolved_linear_depth_frame_buffer, build.view->resolved_linear_depth_texture)) {
            return false;
        }
    }
    auto const previous_flags = build.view->resolved_linear_depth_texture->flags;
    build.view->previous_linear_depth_texture = created_depth_texture(build, previous_flags, PREVIOUS_LINEAR_DEPTH_SLOT, 0);
    if (!report_missing(build, build.view->previous_linear_depth_texture.get(), "Failed to create render target texture")) {
        return false;
    }
    if (!create_depth_copy_frame_buffer(build, build.view->previous_linear_depth_frame_buffer, build.view->previous_linear_depth_texture)) {
        return false;
    }
    std::array const elements = {texture_element(FrameBufferSlot::color0, build.view->linear_depth_texture),
                                 render_buffer_element(FrameBufferSlot::depth, build.depth_buffer)};
    build.view->linear_depth_frame_buffer = build_frame_buffer(FrameBufferUsage::linear_depth, elements.size(), elements.data());
    return report_missing(build, build.view->linear_depth_frame_buffer.get(), "Failed to create depth pass frame buffer");
}

bool create_float_color_fallback(GBufferBuild& build) {
    TextureImageLevels levels;
    auto image = std::make_unique<TextureImage>();
    image->copy_data(FLOAT_COLOR_FALLBACK_DATA_SIZE, nullptr);
    image->format = PixelFormat::r32_float;
    image->size = {.width = 1, .height = 1};
    image->pitch = 4;
    std::memcpy(image->stored_data(), &FLOAT_COLOR_FALLBACK_VALUE, sizeof(FLOAT_COLOR_FALLBACK_VALUE));
    levels.clear();
    levels.add(std::move(image));
    auto const flags = clamp_flags | point_filter_flag;
    build.view->float_color_fallback_texture = levels.create_texture(&flags, 0);
    auto const created = report_missing(build, build.view->float_color_fallback_texture.get(),"Failed to create float color fallback texture");
    return created;
}

bool create_ambient_occlusion(GBufferBuild& build) {
    if ((*build.flags & without_ambient_occlusion_view_flag) != 0) {
        return true;
    }
    auto* const created = new AmbientOcclusionHelper();
    build.ambient_occlusion.reset(created);
    auto options = with_flag(AmbientOcclusionOption{}, AmbientOcclusionOption::multisampled, build.multisampled);
    options = with_flag(options, AmbientOcclusionOption::temporal_history, (build.initial_flags & temporal_history_view_flag) != 0);
    if (created->initialize(build.job, &build.size, &options)) {
        return true;
    }
    build.ambient_occlusion.reset();
    return false;
}

bool albedo_reusable_for_postfx(GBufferBuild const& build, Texture const* texture) {
    return texture != nullptr && texture->flags == (render_target_flag | srgb_flag | clamp_flags) && texture->msaa == 0 &&
           texture->format == PixelFormat::rgba8 && (build.initial_flags & shared_color_textures_view_flag) == 0;
}

bool create_postfx_target(GBufferBuild& build, std::size_t index, std::shared_ptr<Texture> const& source) {
    auto& texture = build.view->postfx_textures[index];
    if (albedo_reusable_for_postfx(build, source.get())) {
        texture = source;
        build.view->postfx_texture_shared[index] = 1;
    } else {
        auto flags = render_target_flag | srgb_flag | clamp_flags;
        texture = create_render_texture(&build.size, PixelFormat::rgba8, &flags, 0);
        build.view->postfx_texture_shared[index] = 0;
    }
    if (!report_missing(build, texture.get(), "Failed to create render target texture")) {
        return false;
    }
    auto const element = texture_element(FrameBufferSlot::color0, texture);
    build.view->postfx_frame_buffers[index] = build_frame_buffer(FrameBufferUsage::postfx, 1, &element);
    return report_missing(build, build.view->postfx_frame_buffers[index].get(), "Failed to create postfx texture frame buffer");
}

bool create_postfx_targets(GBufferBuild& build) {
    if ((*build.flags & shared_color_textures_view_flag) != 0) {
        return true;
    }
    return create_postfx_target(build, 0, build.view->albedo_texture) && create_postfx_target(build, 1, build.view->material_texture);
}

std::int32_t quarter_extent(std::int32_t extent) {
    return std::max((extent + 3) / 4, 1);
}

bool create_light_shafts(GBufferBuild& build) {
    gui::Size const size = {.width = quarter_extent(build.size.width), .height = quarter_extent(build.size.height)};
    auto flags = clamp_flags | point_filter_flag;
    build.view->light_shafts_texture = create_render_texture(&size, PixelFormat::rgba8, &flags, 0);
    if (!report_missing(build, build.view->light_shafts_texture.get(), "Failed to create render target texture")) {
        return false;
    }
    auto const element = texture_element(FrameBufferSlot::color0, build.view->light_shafts_texture);
    build.view->light_shafts_frame_buffer = build_frame_buffer(FrameBufferUsage::postfx, 1, &element);
    return report_missing(build, build.view->light_shafts_frame_buffer.get(), "Failed to create light shafts frame buffer");
}

void finish_g_buffer(GBufferBuild& build) {
    build.view->ambient_occlusion = std::move(build.ambient_occlusion);
    build.view->white_texture = create_constant_color_texture(0xffffffff, false);
}

bool build_g_buffer(GBufferBuild& build) {
    auto const scene_color_flags =
        build.multisampled ? multisample_flag | render_target_flag | clamp_flags | point_filter_flag : render_target_flag | clamp_flags;
    if (!create_scene_color(build, scene_color_flags) || !create_temporal_emission(build) || !create_depth_buffer(build)) {
        return false;
    }
    auto const geometry_flags = build.multisampled ? multisample_flag | clamp_flags | point_filter_flag : clamp_flags;
    if (!create_geometry_textures(build, geometry_flags) || !create_motion_vectors(build, geometry_flags) || !create_albedo(build)) {
        return false;
    }
    if (!create_forward_frame_buffer(build) || !create_deferred_frame_buffer(build) || !create_linear_depth(build)) {
        return false;
    }
    if (!create_float_color_fallback(build) || !create_ambient_occlusion(build) || !create_postfx_targets(build) || !create_light_shafts(build)) {
        return false;
    }
    finish_g_buffer(build);
    return true;
}

}

bool motion_vectors_supported() {
    auto* const renderer = Renderer::instance();
    if (renderer == nullptr) {
        return false;
    }
    std::int32_t attachments = 0;
    renderer->get_integer(RendererInteger::maximum_color_attachments, &attachments);
    if (attachments < 5) {
        return false;
    }
    return renderer->get_boolean(RendererBoolean::compact_deferred_formats);
}

std::unique_ptr<MainView> create_g_buffer(JobState& job, gui::Size size, gui::Size render_size, std::uint8_t msaa, std::uint16_t const* flags) {
    GBufferBuild build = {.job = job, .size = size, .msaa = msaa, .flags = flags, .initial_flags = *flags};
    build.multisampled = is_multisample(msaa);
    query_motion_vector_support(build);
    build.mrt_srgb_write_behaviour = RendererStaticFlags::instance().mrt_srgb_write_behaviour;
    build.formats = deferred_formats(Renderer::instance());
    auto const view_flags = *flags;
    auto* const view = new MainView(&view_flags, size, render_size, msaa);
    std::unique_ptr<MainView> result(view);
    build.view = view;
    if (!build_g_buffer(build)) {
        result.reset();
    }
    return result;
}

}
