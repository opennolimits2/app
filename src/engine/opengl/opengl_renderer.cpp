#include "engine/opengl/opengl_renderer.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine_creation_parameters.hpp"
#include "engine/engine_option.hpp"
#include "engine/engine_shutdown.hpp"
#include "engine/file_path.hpp"
#include "engine/glsl/glsl_code_generator.hpp"
#include "engine/glsl/glsl_low_level_shader_program_code_generator.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/lowlevelshader/low_level_shader_program.hpp"
#include "engine/lowlevelshader/low_level_shader_program_code_generator.hpp"
#include "engine/lowlevelshader/simple_string_parser.hpp"
#include "engine/material.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/opengl/default_framebuffer.hpp"
#include "engine/opengl/gl_dynamic_draw.hpp"
#include "engine/opengl/gl_frame_buffer.hpp"
#include "engine/opengl/gl_index_buffer.hpp"
#include "engine/opengl/gl_render_buffer.hpp"
#include "engine/opengl/gl_renderer_context.hpp"
#include "engine/opengl/gl_shared_sampler.hpp"
#include "engine/opengl/gl_stream_buffer_base.hpp"
#include "engine/opengl/gl_texture.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/opengl/opengl_draw.hpp"
#include "engine/opengl/opengl_program.hpp"
#include "engine/opengl/opengl_resources.hpp"
#include "engine/opengl/opengl_stream_buffer.hpp"
#include "engine/opengl/opengl_texture.hpp"
#include "engine/opengl/opengl_vertex_buffer.hpp"
#include "engine/opengl/state_uniform_block.hpp"
#include "engine/program_environment.hpp"
#include "engine/projection.hpp"
#include "engine/render_buffer.hpp"
#include "engine/render_pass.hpp"
#include "engine/render_pass_object.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/renderer_light_state.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/shader_defines.hpp"
#include "engine/shader_program.hpp"
#include "engine/shared_resource.hpp"
#include "engine/shared_resource_class.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/system.hpp"
#include "engine/texture.hpp"
#include "engine/texture_creation.hpp"
#include "engine/texture_image.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace engine::opengl {
using glsl::GLSLGeneratorOptions;
using glsl::GLSLLowLevelShaderProgramCodeGenerator;
using glsl::ProgramParameter;
using glsl::ShaderBindingType;
using glsl::ShaderReflection;
using glsl::ShaderType;
using glsl::ShaderUniformGroup;

bool debug_output_requested() {
    return RendererStaticFlags::instance().opengl_debug_output;
}

namespace {
std::uint8_t seamless_cube_map_enabled = 0;

constexpr std::uint32_t DEFAULT_ALIGNMENT = 0x10;
constexpr std::uint32_t STORAGE_INDEX_STREAM_CAPACITY = 0x1dff88;
constexpr std::uint32_t STORAGE_INSTANCE_STREAM_CAPACITY = 0x95da80;
constexpr std::uint32_t INDEX_STREAM_CAPACITY = 0xfffc;
constexpr std::uint32_t INSTANCE_STREAM_CAPACITY = 0xffc0;
constexpr std::size_t UNIFORM_BUFFER_SIZE = 0x4a0;

constexpr GLenum DEBUG_TYPE_ERROR = 0x824c;
constexpr GLenum DEBUG_TYPE_DEPRECATED_BEHAVIOR = 0x824d;
constexpr GLenum DEBUG_TYPE_UNDEFINED_BEHAVIOR = 0x824e;
constexpr GLenum DEBUG_TYPE_PORTABILITY = 0x824f;
GLStreamBufferBase* create_index_stream_buffer(bool buffer_storage) {
    if (buffer_storage) {
        return create_buffer_storage_stream_buffer(StreamBufferMode::index, STORAGE_INDEX_STREAM_CAPACITY, "StreamIndexBuffer");
    }
    return create_buffer_data_zero_stream_buffer(StreamBufferMode::index, INDEX_STREAM_CAPACITY);
}

GLStreamBufferBase* create_instance_stream_buffer(bool buffer_storage) {
    if (buffer_storage) {
        return create_buffer_storage_stream_buffer(StreamBufferMode::vertex, STORAGE_INSTANCE_STREAM_CAPACITY, "StreamInstanceBuffer");
    }
    return create_buffer_data_zero_stream_buffer(StreamBufferMode::vertex, INSTANCE_STREAM_CAPACITY);
}

void enable_seamless_cube_maps(OpenGLCapabilities const& capabilities) {
    auto const version = capabilities.gl_version;
    seamless_cube_map_enabled = version > 0x301;
    if (capabilities.vendor_id == Vendor::nvidia) {
        if (version <= 0x3ff) {
            seamless_cube_map_enabled = 0;
            return;
        }
    } else if (version < 0x302) {
        return;
    }
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
}

void create_frame_fences(OpenGLCapabilities const& capabilities) {
    if (capabilities.sync_objects) {
        frame_fences = {};
    }
}

void initialize_blend_and_stencil() {
    blend_function_cache() = {.source = 0x302, .destination = 0x303};
    glBlendFunc(0x302, 0x303);
    auto& stencil = stencil_state();
    stencil.function = GL_ALWAYS;
    stencil_reference() = 0;
    GLint mask = 0;
    glGetIntegerv(GL_STENCIL_VALUE_MASK, &mask);
    stencil.value_mask = mask;
    glStencilFunc(stencil.function, stencil_reference(), static_cast<GLuint>(mask));
    stencil.fail = GL_KEEP;
    stencil.depth_fail = GL_KEEP;
    stencil.depth_pass = GL_KEEP;
    glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
}

void create_strip_index_buffer() {
    auto const line = System::processor_information(ProcessorInformation::cache_line_size);
    auto const alignment = (line & 0xffff000f) == 0 && line != 0 ? line : DEFAULT_ALIGNMENT;
    ASSERT((alignment & 0xf) == 0);
    auto* const scratch = static_cast<std::uint16_t*>(allocate_aligned_elements(alignment & 0xffff, 1, INDEX_STREAM_CAPACITY));
    index_scratch = scratch;
    std::memset(scratch, 0, INDEX_STREAM_CAPACITY);
    strip_index_buffer = 0;
    glGenBuffers(1, &strip_index_buffer);
    auto const name = strip_index_buffer;
    if (bound_element_buffer != name) {
        bind_element_buffer(name);
    }
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, INDEX_STREAM_CAPACITY, index_scratch, GL_STREAM_DRAW);
    if (bound_element_buffer != 0) {
        bind_element_buffer(0);
    }
}

void fill_instance_stream_buffer(GLStreamBufferBase* buffer) {
    if (static_cast<GLStreamBufferWithSingleBuffer<StreamBufferMode::vertex>*>(buffer)->has_persistent_mapping()) {
        return;
    }
    auto const zeros = std::make_unique<std::byte[]>(INSTANCE_STREAM_CAPACITY);
    std::int64_t offset = 0;
    instance_stream_buffer->upload(INSTANCE_STREAM_CAPACITY, zeros.get(), &offset);
}

void create_uniform_buffer() {
    glGenBuffers(1, &uniform_buffer);
    upload_uniform_buffer();
}

PixelFormat detect_back_buffer_format(bool modern_profile, GLint& red, GLint& alpha) {
    if (!modern_profile) {
        return PixelFormat::none;
    }
    if (bound_framebuffer != 0) {
        bind_framebuffer(GL_FRAMEBUFFER, 0);
    }
    auto format = PixelFormat::none;
    get_framebuffer_attachment_parameteriv(GL_FRAMEBUFFER, GL_BACK_LEFT, GL_FRAMEBUFFER_ATTACHMENT_RED_SIZE, &red);
    if (red == 8) {
        get_framebuffer_attachment_parameteriv(GL_FRAMEBUFFER, GL_BACK_LEFT, GL_FRAMEBUFFER_ATTACHMENT_ALPHA_SIZE, &alpha);
        format = alpha == 8 ? PixelFormat::rgba8 : PixelFormat::rgbx8;
    }
    auto const bound = bound_framebuffer;
    if (bound != 0) {
        bind_framebuffer(GL_FRAMEBUFFER, bound);
    }
    return format;
}

constexpr std::uint32_t TEXTURE_UNIT_COUNT = 16;
constexpr std::array<GLenum, 4> TEXTURE_TARGETS = {0xde0, 0xde1, 0x806f, 0x84f5};

HeadMountedDisplayEye eye_of_mode(MirrorMode mode) {
    if (mode == MirrorMode::right_eye) {
        return HeadMountedDisplayEye::right;
    }
    if (mode == MirrorMode::left_eye) {
        return HeadMountedDisplayEye::left;
    }
    return HeadMountedDisplayEye::none;
}

void activate_texture_unit(GLuint unit) {
    if (active_texture_unit() == unit) {
        return;
    }
    active_texture_unit() = unit;
    glActiveTexture(unit + GL_TEXTURE0);
}

void unbind_cached_texture_units() {
    auto& units = texture_units();
    for (auto unit = static_cast<std::int64_t>(TEXTURE_UNIT_COUNT) - 1; unit >= 0; --unit) {
        auto& binding = units[static_cast<std::size_t>(unit)];
        if (binding.sampler != 0) {
            binding.sampler = 0;
            glBindSampler(static_cast<GLuint>(unit), 0);
        }
        if (binding.target == 0) {
            continue;
        }
        activate_texture_unit(static_cast<GLuint>(unit));
        glBindTexture(binding.target, 0);
        binding.texture = 0;
        binding.target = 0;
    }
    if (active_texture_unit() != 0) {
        active_texture_unit() = 0;
        glActiveTexture(GL_TEXTURE0);
    }
}

void unbind_all_texture_targets(std::uint64_t unit_count) {
    auto& units = texture_units();
    for (auto remaining = unit_count; remaining != 0; --remaining) {
        auto const unit = remaining - 1;
        if (remaining <= TEXTURE_UNIT_COUNT) {
            units[unit] = {};
        }
        glBindSampler(static_cast<GLuint>(unit), 0);
        glActiveTexture(static_cast<GLenum>(unit) + GL_TEXTURE0);
        for (auto const target : TEXTURE_TARGETS) {
            glBindTexture(target, 0);
        }
    }
}

void keep_mirror(GLFrameBuffer* frame_buffer, gui::Rect const& viewport) {
    if (mirror_texture.get() != frame_buffer) {
        mirror_texture = IntrusivePointer<GLFrameBuffer>::retained(frame_buffer);
    }
    mirror_viewport() = viewport;
}

}

namespace {

void wait_until_signaled(GLsync const* fence) {
    if (glClientWaitSync(*fence, 0, 0) != GL_TIMEOUT_EXPIRED) {
        return;
    }
    glClientWaitSync(*fence, GL_SYNC_FLUSH_COMMANDS_BIT, 0);
    if (glClientWaitSync(*fence, GL_SYNC_FLUSH_COMMANDS_BIT, 500000) != GL_TIMEOUT_EXPIRED) {
        return;
    }
    System::sleep(1);
    if (glClientWaitSync(*fence, GL_SYNC_FLUSH_COMMANDS_BIT, 0) != GL_TIMEOUT_EXPIRED) {
        return;
    }
    std::int32_t delay = 1;
    do {
        delay = (delay < 2 ? delay : 2) + 1;
        System::sleep(static_cast<std::uint32_t>(delay));
    } while (glClientWaitSync(*fence, GL_SYNC_FLUSH_COMMANDS_BIT, 0) == GL_TIMEOUT_EXPIRED);
}
}

bool OpenGLRenderer::get_boolean(RendererBoolean type) const {
    auto const modern = modern_profile;
    switch (type) {
    case RendererBoolean::document_edited:
        log_at_level(LogLevel::warning)("getBoolean(ERendererBool::e_DOCMODIFIED) not implemented yet\n");
        return false;
    case RendererBoolean::multisample_textures:
    case RendererBoolean::red_green_textures:
    case RendererBoolean::hardware_shadow_mapping:
    case RendererBoolean::hardware_shadow_mapping_pcf:
    case RendererBoolean::opengl:
    case RendererBoolean::rgb10a2_render_targets:
    case RendererBoolean::compact_deferred_formats:
    case RendererBoolean::instancing:
        return modern;
    case RendererBoolean::texture_fetch:
        return modern && capabilities.gl_version >= 0x400 && capabilities.shading_language_version > 0x3ff;
    case RendererBoolean::frame_buffer_objects:
        return modern || capabilities.framebuffer_object;
    case RendererBoolean::depth_textures:
        return modern || capabilities.depth_texture;
    case RendererBoolean::non_power_of_two_textures:
        return modern || capabilities.texture_non_power_of_two;
    case RendererBoolean::bgra_read_preferred:
        return capabilities.read_pixels_bgra_preferred;
    case RendererBoolean::bgra_upload_preferred:
        return capabilities.read_pixels_reserved_preference;
    case RendererBoolean::seamless_cube_maps:
        return seamless_cube_map_enabled != 0;
    case RendererBoolean::s3tc_compression:
        return capabilities.s3tc_texture_compression;
    case RendererBoolean::bgr5x1_textures:
    case RendererBoolean::bgr5a1_textures:
    case RendererBoolean::separate_sampler_registers:
    case RendererBoolean::direct3d_9:
    case RendererBoolean::direct3d_11:
    case RendererBoolean::persistent_pixel_buffers:
        return false;
    case RendererBoolean::automatic_mipmaps:
        return capabilities.generate_mipmap;
    case RendererBoolean::polygon_offset:
    case RendererBoolean::vertex_buffer_pooling_disabled:
    case RendererBoolean::mrt_srgb_write_detection:
        return true;
    case RendererBoolean::persistent_stream_buffers:
        return capabilities.buffer_storage;
    case RendererBoolean::texture_lod_bias:
        return modern || capabilities.texture_lod_bias;
    case RendererBoolean::depth_buffer_float:
        return modern || capabilities.depth_buffer_float;
    case RendererBoolean::amd_vendor:
        return capabilities.vendor_id == Vendor::amd;
    case RendererBoolean::nvidia_vendor:
        return capabilities.vendor_id == Vendor::nvidia;
    case RendererBoolean::apple_vendor:
        return capabilities.vendor_id == Vendor::apple;
    default:
        return Renderer::get_boolean(type);
    }
}

LogLevel debug_message_level(GLenum type) {
    switch (type) {
    case DEBUG_TYPE_ERROR:
        return LogLevel::error;
    case DEBUG_TYPE_DEPRECATED_BEHAVIOR:
    case DEBUG_TYPE_UNDEFINED_BEHAVIOR:
    case DEBUG_TYPE_PORTABILITY:
        return LogLevel::warning;
    default:
        return LogLevel::system;
    }
}

bool OpenGLRenderer::create_device_objects(BackBufferSize const* size) {
    capabilities.detect_vendor();
    renderer_description().assign(capabilities.renderer);
    back_buffer_size() = *size;
    unpack_alignment_cache() = 4;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    unpack_row_length_cache = 0;
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    if (!capabilities.initialize(size)) {
        return false;
    }
#if !defined(__APPLE__)
    if (debug_output_requested() && capabilities.debug_output) {
        log_at_level(LogLevel::notice)("Enabling OpenGL Debug callback\n");
        glDebugMessageCallback(
            [](GLenum, GLenum type, GLuint, GLenum, GLsizei, GLchar const* message, void const*) {
                leveled_log()(debug_message_level(type), "OPENGL Debug Message: %s\n", message);
            },
            nullptr);
        glEnable(GL_DEBUG_OUTPUT);
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
    }
#endif
    enable_seamless_cube_maps(capabilities);
    create_frame_fences(capabilities);
    initialize_blend_and_stencil();
    index_stream_buffer.reset(create_index_stream_buffer(capabilities.buffer_storage));
    create_strip_index_buffer();
    instance_stream_buffer.reset(create_instance_stream_buffer(capabilities.buffer_storage));
    fill_instance_stream_buffer(instance_stream_buffer.get());
    instance_stream_buffer->unbind_array_buffer();
    create_uniform_buffer();
    GLint red = 0;
    GLint alpha = 0;
    auto const format = detect_back_buffer_format(modern_profile, red, alpha);
    if (format != PixelFormat::none) {
        back_buffer_format = format;
        return true;
    }
    log_at_level(LogLevel::error)("Internal error: unsupported back buffer format (R=%d bits, A=%d bits)\n", red, alpha);
    back_buffer_format = PixelFormat::rgbx8;
    return true;
}

void GLRendererContext::finish_frame() const {
    auto const mode = frame_latency_mode();
    if (mode == FrameLatencyMode::double_buffered || mode == FrameLatencyMode::triple_buffered) {
        auto const* renderer = OpenGLRenderer::instance();
        if (renderer->capabilities.sync_objects) {
            auto& fence = frame_fences[static_cast<std::size_t>(frame_fence_index)];
            wait_for_fence(&fence, true);
            fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
            auto const limit = mode == FrameLatencyMode::double_buffered ? 2 : 3;
            auto& index = frame_fence_index;
            index = index + 1 >= limit ? 0 : index + 1;
            return;
        }
        return;
    }
    if (mode != FrameLatencyMode::single_buffered) {
        return;
    }
    if (!OpenGLRenderer::instance()->capabilities.sync_objects) {
        glFinish();
        return;
    }
    auto const sync = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    if (sync == nullptr) {
        return;
    }
    wait_until_signaled(&sync);
    glDeleteSync(sync);
}

BackBufferSize render_target_size(GLFrameBuffer const* target) {
    if (target != nullptr) {
        return {.width = target->width, .height = target->height};
    }
    return back_buffer_size();
}

namespace {
void apply_light_direction(Vector3<float> const& source) {
    auto& direction = current_light_direction();
    direction.x = source.x;
    direction.y = source.y;
    direction.z = source.z;
}
}

void apply_light_command(LightCommand const& command) {
    apply_light_direction(command.direction);
    current_light_color() = command.color;
}

void apply_sun_light_command(SunLightCommand const& command) {
    update_sun_light_colors();
    apply_light_direction(command.direction);
}

void wait_for_fence(GLsync* fence, bool remove) {
    if (*fence == nullptr) {
        return;
    }
    wait_until_signaled(fence);
    if (!remove) {
        return;
    }
    glDeleteSync(*fence);
    *fence = nullptr;
}

void unbind_texture(GLuint texture) {
    if (texture == 0) {
        return;
    }
    auto& units = texture_units();
    for (std::uint32_t unit = 0; unit < TEXTURE_UNIT_COUNT; ++unit) {
        auto& binding = units[unit];
        if (binding.texture != texture) {
            continue;
        }
        if (active_texture_unit() != unit) {
            active_texture_unit() = unit;
            glActiveTexture(unit + GL_TEXTURE0);
        }
        glBindTexture(binding.target, 0);
        binding.texture = 0;
        binding.target = 0;
    }
}

void unbind_texture_unit(GLuint unit) {
    if (unit > TEXTURE_UNIT_COUNT - 1) {
        return;
    }
    auto& binding = texture_units()[unit];
    auto const target = binding.target;
    if (target == 0) {
        return;
    }
    binding.target = 0;
    if (binding.texture == 0) {
        return;
    }
    binding.texture = 0;
    if (active_texture_unit() != unit) {
        active_texture_unit() = unit;
        glActiveTexture(unit + GL_TEXTURE0);
    }
    glBindTexture(target, 0);
}

void upload_uniform_buffer() {
    auto const name = uniform_buffer;
    if (bound_uniform_buffer_bases[0] != name) {
        bound_uniform_buffer_bases[0] = name;
        bound_uniform_buffer = name;
        glBindBufferBase(GL_UNIFORM_BUFFER, 0, name);
    } else if (bound_uniform_buffer != name) {
        bound_uniform_buffer = name;
        glBindBuffer(GL_UNIFORM_BUFFER, name);
    }
    glBufferData(GL_UNIFORM_BUFFER, UNIFORM_BUFFER_SIZE, &StateUniformBlock::instance(), GL_DYNAMIC_DRAW);
}

bool GLReadColorPixelsCache::finish_read(void const*, bool flip_vertically, void* destination) {
    if (start_read_result == StartReadResult::pending) {
        if (fence != nullptr && glClientWaitSync(fence, 0, 0) == GL_TIMEOUT_EXPIRED) {
            return false;
        }
    } else {
        ASSERT(start_read_result != StartReadResult::failure);
    }
    auto const finish = [this] {
        if (fence != nullptr) {
            glDeleteSync(fence);
            fence = nullptr;
        }
        start_read_result = StartReadResult::failure;
        bytes_per_pixel = 0;
        width = 0;
        height = 0;
        return true;
    };
    if (destination == nullptr) {
        return finish();
    }
    auto const row_bytes = std::int64_t{width} * bytes_per_pixel;
    auto rows = std::int64_t{height};
    auto* const output = static_cast<std::uint8_t*>(destination);
    auto const copy = [&](std::uint8_t const* source, std::int64_t row_size) {
        if (!flip_vertically) {
            std::memcpy(output, source, static_cast<std::size_t>(std::int64_t{static_cast<std::int32_t>(row_bytes) * static_cast<std::int32_t>(rows)}));
            return;
        }
        if (static_cast<std::int32_t>(rows) == 0 || static_cast<std::int32_t>(row_bytes) == 0) {
            return;
        }
        auto* row = output + (rows - 1) * row_size;
        do {
            --rows;
            std::memcpy(row, source, static_cast<std::size_t>(row_size));
            source += row_size;
            row -= row_size;
        } while (rows != 0);
    };
    if (buffer_storage) {
        ASSERT(buffer_storage_mapped_ptr != nullptr);
        copy(buffer_storage_mapped_ptr, row_bytes);
        return finish();
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, pixel_buffer);
    auto const* const mapped = static_cast<std::uint8_t const*>(glMapBuffer(GL_PIXEL_PACK_BUFFER, GL_READ_ONLY));
    if (mapped != nullptr) {
        copy(mapped, std::int64_t{static_cast<std::int32_t>(row_bytes)});
        glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    return finish();
}

GLReadColorPixelsCache::~GLReadColorPixelsCache() {
    bool locked = false;
    auto* const context = RendererContext::acquire(OpenGLRenderer::instance(), &locked);
    if (pixel_buffer != 0) {
        if (buffer_storage && buffer_storage_mapped_ptr != nullptr) {
            glBindBuffer(GL_PIXEL_PACK_BUFFER, pixel_buffer);
            glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
            buffer_storage_mapped_ptr = nullptr;
            glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        }
        glDeleteBuffers(1, &pixel_buffer);
        pixel_buffer = 0;
    }
    if (fence != nullptr) {
        glDeleteSync(fence);
        fence = nullptr;
    }
    context->release(locked);
}

bool GLReadColorPixelsCache::is_read_complete() const {
    if (start_read_result == StartReadResult::failure) {
        return false;
    }
    if (fence == nullptr) {
        return false;
    }
    return glClientWaitSync(fence, 0, 0) != GL_TIMEOUT_EXPIRED;
}

bool GLReadColorPixelsCache::start_read(RendererContext*, FrameBuffer* source, std::uint32_t attachment, ViewportRectangle const* viewport,
                                        PixelFormat format, bool asynchronous) {
    auto* const frame_buffer = static_cast<GLFrameBuffer*>(source);
    constexpr GLbitfield PERSISTENT_READ_ACCESS = 0xc1;
    start_read_result = StartReadResult::failure;
    auto const frame_buffer_name = frame_buffer != nullptr ? frame_buffer->framebuffer_name : GLuint{0};
    auto const previous_frame_buffer = bound_framebuffer;
    auto const bind_frame_buffer = [](GLuint name) {
        if (bound_framebuffer == name) {
            return;
        }
        ++framebuffer_bind_count;
        bound_framebuffer = name;
        bind_framebuffer(GL_FRAMEBUFFER, name);
    };
    bind_frame_buffer(frame_buffer_name);
    if (frame_buffer_name != 0) {
        if (attachment > 4) {
            return false;
        }
        read_buffer(attachment + 0x8ce0);
    } else {
        if (attachment != 0) {
            return false;
        }
        read_buffer(GL_BACK);
    }
    bytes_per_pixel = 0;
    GLenum pixel_format = GL_RED;
    GLenum pixel_type = GL_FLOAT;
    std::uint8_t pixel_bytes = 4;
    switch (format) {
    case PixelFormat::rgba8:
        pixel_type = OpenGLRenderer::instance()->capabilities.gl_version > 0x101 ? GL_UNSIGNED_INT_8_8_8_8_REV : GL_UNSIGNED_BYTE;
        pixel_format = GL_RGBA;
        break;
    case PixelFormat::bgra8:
        pixel_type = OpenGLRenderer::instance()->capabilities.gl_version > 0x101 ? GL_UNSIGNED_INT_8_8_8_8_REV : GL_UNSIGNED_BYTE;
        pixel_format = GL_BGRA;
        break;
    case PixelFormat::rgb10a2:
        pixel_format = GL_RGBA;
        pixel_type = GL_UNSIGNED_INT_2_10_10_10_REV;
        break;
    case PixelFormat::rgba16_float:
        pixel_format = GL_RGBA;
        pixel_type = GL_HALF_FLOAT;
        pixel_bytes = 8;
        break;
    case PixelFormat::r32_float:
        break;
    default:
        ASSERT(!"startReadColorPixels: unsupported image format");
    }
    bytes_per_pixel = pixel_bytes;
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    auto const required_size = static_cast<std::uint64_t>(std::int64_t{viewport->width} * std::int64_t{viewport->height} * bytes_per_pixel);
    if (pixel_buffer_size == required_size) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, pixel_buffer);
    } else {
        pixel_buffer_size = required_size;
        if (buffer_storage) {
            if (pixel_buffer != 0) {
                if (buffer_storage_mapped_ptr != nullptr) {
                    glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
                    buffer_storage_mapped_ptr = nullptr;
                }
                glDeleteBuffers(1, &pixel_buffer);
                pixel_buffer = 0;
            }
            glGenBuffers(1, &pixel_buffer);
            glBindBuffer(GL_PIXEL_PACK_BUFFER, pixel_buffer);
#if !defined(__APPLE__)
            glBufferStorage(GL_PIXEL_PACK_BUFFER, static_cast<GLsizeiptr>(required_size), nullptr, PERSISTENT_READ_ACCESS);
#endif
            buffer_storage_mapped_ptr = static_cast<std::uint8_t const*>(
                glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, static_cast<GLsizeiptr>(required_size), PERSISTENT_READ_ACCESS));
        } else {
            glBindBuffer(GL_PIXEL_PACK_BUFFER, pixel_buffer);
            glBufferData(GL_PIXEL_PACK_BUFFER, static_cast<GLsizeiptr>(required_size), nullptr, GL_STREAM_READ);
        }
    }
    read_pixels(viewport->x, viewport->y, viewport->width, viewport->height, pixel_format, pixel_type, nullptr);
    GLsync new_fence = nullptr;
    if (asynchronous) {
        new_fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    }
    if (fence != nullptr) {
        glDeleteSync(fence);
    }
    fence = new_fence;
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    bind_frame_buffer(previous_frame_buffer);
    width = viewport->width;
    height = viewport->height;
    auto result = StartReadResult::finished;
    if (asynchronous && fence != nullptr) {
        result = StartReadResult::pending;
    }
    start_read_result = result;
    return true;
}

void GLRendererContext::set_texture_lod_bias(float bias) const {
    auto const* renderer = OpenGLRenderer::instance();
    for (auto unit = static_cast<std::int32_t>(TEXTURE_UNIT_COUNT) - 1; unit >= 0; --unit) {
        unbind_texture_unit(static_cast<GLuint>(unit));
    }
    auto& samplers = shared_samplers();
    auto unbound = false;
    for (auto const& weak : samplers) {
        auto const sampler = weak.lock();
        if (sampler == nullptr || sampler->global_filtering != 1 || sampler->filter_level < TextureFilter::bilinear) {
            continue;
        }
        unbind_sampler(nullptr, sampler->sampler_name);
        unbound = true;
    }
    if (unbound) {
        glFinish();
    }
    auto const limit = std::fmax(renderer->capabilities.max_texture_lod_bias, 2.0f);
    auto const lowest = -limit;
    auto const upper_clamped = limit > bias ? bias : limit;
    auto const clamped = lowest < bias ? upper_clamped : lowest;
    for (auto const& weak : samplers) {
        auto const sampler = weak.lock();
        if (sampler == nullptr || sampler->global_filtering != 1 || sampler->filter_level < TextureFilter::bilinear) {
            continue;
        }
        glSamplerParameterf(sampler->sampler_name, GL_TEXTURE_LOD_BIAS, clamped);
    }
}

void GLRendererContext::present_to_head_mounted_display(FrameBuffer* presented, MirrorMode mode, std::int32_t view_index,
                                                        std::int32_t view_count, gui::Rect const& viewport) {
    auto* const frame_buffer = static_cast<GLFrameBuffer*>(presented);
    if (frame_buffer == nullptr) {
        return;
    }
    auto* const display = head_mounted_display();
    if (display == nullptr) {
        OpenGLRenderer::instance()->draw_mirror(this, frame_buffer, mode, viewport);
        return;
    }
    auto const* const color_texture = static_cast<GLTexture const*>(frame_buffer->textures[0].get());
    if (color_texture == nullptr) {
        return;
    }
    unbind_cached_texture_units();
    std::uint64_t const texture_name = color_texture->active_texture_name;
    display->submit_eye_effect(this, &texture_name, eye_of_mode(mode), 0);
    auto const unit_count = OpenGLRenderer::instance()->capabilities.max_texture_image_units;
    if (unit_count >= 1) {
        unbind_all_texture_targets(static_cast<std::uint32_t>(unit_count));
    }
    active_texture_unit() = 0;
    glActiveTexture(GL_TEXTURE0);
    if (view_count - 1 != view_index) {
        return;
    }
    keep_mirror(frame_buffer, viewport);
}

GLReadColorPixelsCache::GLReadColorPixelsCache() {
    auto const* const renderer = OpenGLRenderer::instance();
    if (!renderer->capabilities.pixel_buffer_object) {
        throw_runtime_exception("OpenGL pixel buffer object not available");
    }
    if (!renderer->capabilities.sync_objects) {
        throw_runtime_exception("OpenGL pixel buffer object no fence available");
    }
    if (renderer->capabilities.buffer_storage && renderer->get_boolean(RendererBoolean::persistent_pixel_buffers)) {
        buffer_storage = true;
        return;
    }
    glGenBuffers(1, &pixel_buffer);
}
}

namespace engine::opengl {
OwnedDynamicDraw OpenGLRenderer::create_dynamic_draw() {
    OwnedDynamicDraw created;
    RendererContextLock const context_lock(this);
    created.reset(new GLDynamicDraw(context_lock.context));
    return created;
}

char const* OpenGLRenderer::gl_enum_name(GLenum value, bool primitive_type) {
    switch (value) {
    case 0x0:
        return primitive_type ? "GL_POINTS" : "GL_ZERO/GL_NO_ERROR";
    case 0x1:
        return "GL_ONE/GL_LINES";
    case 0x4:
        return "GL_TRIANGLES";
    case 0x5:
        return "GL_TRIANGLE_STRIP";
    case 0x7:
        return "GL_QUADS";
    case 0x200:
        return "GL_NEVER";
    case 0x201:
        return "GL_LESS";
    case 0x202:
        return "GL_EQUAL";
    case 0x203:
        return "GL_LEQUAL";
    case 0x204:
        return "GL_GREATER";
    case 0x205:
        return "GL_NOTEQUAL";
    case 0x206:
        return "GL_GEQUAL";
    case 0x207:
        return "GL_ALWAYS";
    case 0x300:
        return "GL_SRC_COLOR";
    case 0x301:
        return "GL_ONE_MINUS_SRC_COLOR";
    case 0x302:
        return "GL_SRC_ALPHA";
    case 0x303:
        return "GL_ONE_MINUS_SRC_ALPHA";
    case 0x304:
        return "GL_DST_ALPHA";
    case 0x305:
        return "GL_ONE_MINUS_DST_ALPHA";
    case 0x306:
        return "GL_DST_COLOR";
    case 0x307:
        return "GL_ONE_MINUS_DST_COLOR";
    case 0x400:
        return "GL_FRONT_LEFT";
    case 0x401:
        return "GL_FRONT_RIGHT";
    case 0x402:
        return "GL_BACK_LEFT";
    case 0x403:
        return "GL_BACK_RIGHT";
    case 0x404:
        return "GL_FRONT";
    case 0x405:
        return "GL_BACK";
    case 0x408:
        return "GL_FRONT_AND_BACK";
    case 0x500:
        return "GL_INVALID_ENUM";
    case 0x501:
        return "GL_INVALID_VALUE";
    case 0x502:
        return "GL_INVALID_OPERATION";
    case 0x505:
        return "GL_OUT_OF_MEMORY";
    case 0x900:
        return "GL_CW";
    case 0x901:
        return "GL_CCW";
    case 0xb44:
        return "GL_CULL_FACE";
    case 0xb71:
        return "GL_DEPTH_TEST";
    case 0xb90:
        return "GL_STENCIL_TEST";
    case 0xbe2:
        return "GL_BLEND";
    case 0xcf2:
        return "GL_UNPACK_ROW_LENGTH";
    case 0xcf5:
        return "GL_UNPACK_ALIGNMENT";
    case 0xd05:
        return "GL_PACK_ALIGNMENT";
    case 0xde1:
        return "GL_TEXTURE_2D";
    case 0x1401:
        return "GL_UNSIGNED_BYTE";
    case 0x1403:
        return "GL_UNSIGNED_SHORT";
    case 0x1405:
        return "GL_UNSIGNED_INT";
    case 0x1406:
        return "GL_FLOAT";
    case 0x1702:
        return "GL_TEXTURE";
    case 0x1903:
        return "GL_RED";
    case 0x1906:
        return "GL_ALPHA";
    case 0x1907:
        return "GL_RGB";
    case 0x1908:
        return "GL_RGBA";
    case 0x1e00:
        return "GL_KEEP";
    case 0x1e01:
        return "GL_REPLACE";
    case 0x2600:
        return "GL_NEAREST";
    case 0x2601:
        return "GL_LINEAR";
    case 0x2800:
        return "GL_TEXTURE_MAG_FILTER";
    case 0x2801:
        return "GL_TEXTURE_MIN_FILTER";
    case 0x2802:
        return "GL_TEXTURE_WRAP_S";
    case 0x2803:
        return "GL_TEXTURE_WRAP_T";
    case 0x8035:
        return "GL_UNSIGNED_INT_8_8_8_8";
    case 0x8037:
        return "GL_POLYGON_OFFSET_FILL";
    case 0x804f:
        return "GL_RGB4";
    case 0x8050:
        return "GL_RGB5";
    case 0x8051:
        return "GL_RGB8";
    case 0x8056:
        return "GL_RGBA4";
    case 0x8057:
        return "GL_RGB5_A1";
    case 0x8058:
        return "GL_RGBA8";
    case 0x8072:
        return "GL_TEXTURE_WRAP_R";
    case 0x80e1:
        return "GL_BGRA";
    case 0x822e:
        return "GL_R32F";
    case 0x8367:
        return "GL_UNSIGNED_INT_8_8_8_8_REV";
    case 0x83f0:
        return "GL_COMPRESSED_RGB_S3TC_DXT1_EXT";
    case 0x83f1:
        return "GL_COMPRESSED_RGBA_S3TC_DXT1_EXT";
    case 0x83f2:
        return "GL_COMPRESSED_RGBA_S3TC_DXT3_EXT";
    case 0x83f3:
        return "GL_COMPRESSED_RGBA_S3TC_DXT5_EXT";
    case 0x845e:
        return "GL_SECONDARY_COLOR_ARRAY_EXT";
    case 0x84c0:
        return "GL_TEXTURE0";
    case 0x84c1:
        return "GL_TEXTURE1";
    case 0x84c2:
        return "GL_TEXTURE2";
    case 0x84c3:
        return "GL_TEXTURE3";
    case 0x84c4:
        return "GL_TEXTURE4";
    case 0x84c5:
        return "GL_TEXTURE5";
    case 0x84c6:
        return "GL_TEXTURE6";
    case 0x84c7:
        return "GL_TEXTURE7";
    case 0x84c8:
        return "GL_TEXTURE8";
    case 0x84c9:
        return "GL_TEXTURE9";
    case 0x84ca:
        return "GL_TEXTURE10";
    case 0x84cb:
        return "GL_TEXTURE11";
    case 0x84cc:
        return "GL_TEXTURE12";
    case 0x84cd:
        return "GL_TEXTURE13";
    case 0x84ce:
        return "GL_TEXTURE14";
    case 0x84cf:
        return "GL_TEXTURE15";
    case 0x84fe:
        return "GL_TEXTURE_MAX_ANISOTROPY_EXT";
    case 0x8513:
        return "GL_TEXTURE_CUBE_MAP";
    case 0x8515:
        return "GL_TEXTURE_CUBE_MAP_POSITIVE_X";
    case 0x8516:
        return "GL_TEXTURE_CUBE_MAP_NEGATIVE_X";
    case 0x8517:
        return "GL_TEXTURE_CUBE_MAP_POSITIVE_Y";
    case 0x8518:
        return "GL_TEXTURE_CUBE_MAP_NEGATIVE_Y";
    case 0x8519:
        return "GL_TEXTURE_CUBE_MAP_POSITIVE_Z";
    case 0x851a:
        return "GL_TEXTURE_CUBE_MAP_NEGATIVE_Z";
    case 0x8573:
        return "GL_RGB_SCALE";
    case 0x8620:
        return "GL_VERTEX_PROGRAM_ARB";
    case 0x86ae:
        return "GL_DOT3_RGB_ARB";
    case 0x8740:
        return "GL_DOT3_RGB_EXT";
    case 0x8804:
        return "GL_FRAGMENT_PROGRAM_ARB";
    case 0x884c:
        return "GL_TEXTURE_COMPARE_MODE_ARB";
    case 0x884d:
        return "GL_TEXTURE_COMPARE_FUNC_ARB";
    case 0x8866:
        return "GL_QUERY_RESULT";
    case 0x8867:
        return "GL_QUERY_RESULT_AVAILABLE";
    case 0x8892:
        return "GL_ARRAY_BUFFER";
    case 0x8893:
        return "GL_ELEMENT_ARRAY_BUFFER";
    case 0x88b8:
        return "GL_READ_ONLY";
    case 0x88b9:
        return "GL_WRITE_ONLY";
    case 0x88ba:
        return "GL_READ_WRITE";
    case 0x88bf:
        return "GL_TIME_ELAPSED";
    case 0x88e0:
        return "GL_STREAM_DRAW";
    case 0x88e4:
        return "GL_STATIC_DRAW";
    case 0x88e8:
        return "GL_DYNAMIC_DRAW";
    case 0x88eb:
        return "GL_PIXEL_PACK_BUFFER";
    case 0x88ec:
        return "GL_PIXEL_UNPACK_BUFFER";
    case 0x88f0:
        return "GL_DEPTH24_STENCIL8_EXT";
    case 0x8914:
        return "GL_SAMPLES_PASSED";
    case 0x8a11:
        return "GL_UNIFORM_BUFFER";
    case 0x8b30:
        return "GL_FRAGMENT_SHADER";
    case 0x8b31:
        return "GL_VERTEX_SHADER";
    case 0x8ca8:
        return "GL_READ_FRAMEBUFFER";
    case 0x8ca9:
        return "GL_DRAW_FRAMEBUFFER";
    case 0x8ce0:
        return "GL_COLOR_ATTACHMENT0";
    case 0x8ce1:
        return "GL_COLOR_ATTACHMENT1";
    case 0x8ce2:
        return "GL_COLOR_ATTACHMENT2";
    case 0x8ce3:
        return "GL_COLOR_ATTACHMENT3";
    case 0x8ce4:
        return "GL_COLOR_ATTACHMENT4";
    case 0x8d40:
        return "GL_FRAMEBUFFER";
    case 0x9100:
        return "GL_TEXTURE_2D_MULTISAMPLE";
    case 0x9117:
        return "GL_SYNC_GPU_COMMANDS_COMPLETE";
    case 0x9119:
        return "GL_SIGNALED";
    case 0x911a:
        return "GL_ALREADY_SIGNALED";
    case 0x911b:
        return "GL_TIMEOUT_EXPIRED";
    case 0x911c:
        return "GL_CONDITION_SATISFIED";
    case 0x911d:
        return "GL_WAIT_FAILED";
    default:
        return nullptr;
    }
}

std::unique_ptr<ReadColorPixelsCache> OpenGLRenderer::create_pixel_buffer_object() {
    RendererContextLock const context_lock(this);
    return std::make_unique<GLReadColorPixelsCache>();
}

namespace {
constexpr auto screen_program_options = ShaderProgramOption::no_fog | ShaderProgramOption::non_solid | ShaderProgramOption::no_shadow_receive |
                                        ShaderProgramOption::no_shadow_cast | ShaderProgramOption::no_pixel_clip | ShaderProgramOption::no_depth_write |
                                        ShaderProgramOption::linear_shading | ShaderProgramOption::linear_rgb_to_gamma;

constexpr Vector4<float> UNSET_LIGHT_DIRECTION = {.x = -1.0f, .y = -1.0f, .z = -1.0f, .w = 1.0f};

constexpr Vector4<float> UNSET_LIGHT_COLOR = {.x = -1.0f, .y = -1.0f, .z = -1.0f, .w = -1.0f};

void reset_light_states(std::vector<RendererLight>& lights) {
    for (auto& light : lights) {
        light.state_bits = LightStateBit{};
    }
}
}

void OpenGLRenderer::create_screen_shader(JobState& job, std::shared_ptr<Shader>& target, char const* shader_core, bool textured) {
    auto material = Material::create();
    auto program = make_shader_program();
    program->options |= screen_program_options;
    program->render_path = RenderPath::screen;
    program->set_depth_function_always();
    program->set_constant_color(0.0f, 0.0f, 0.0f);
    program->set_constant_alpha(0.0f);
    if (textured) {
        auto* const unit = program->tex_unit(0);
        unit->set_engine_texture(0x2f);
        unit->set_tc_gen_base();
    }
    program->shader_core.assign(shader_core);
    material->set_shader_program(program);
    FilePath directory;
    auto flags = ShaderFlag::screen_space;
    target = create_material_shader(job, material.get(), directory, nullptr, &flags, 0);
}

void OpenGLRenderer::initialize_device_state(BackBufferSize const* window_size, BackBufferSize const* size) {
    auto& viewport = viewport_cache();
    viewport.x = 0;
    viewport.y = 0;
    viewport.width = size->width;
    viewport.height = size->height;
    RendererContextLock const lock(this);
    glViewport(0, 0, size->width, size->height);
    front_face_clockwise() = false;
    glFrontFace(GL_CCW);
    glCullFace(GL_BACK);
    glEnable(GL_CULL_FACE);
    glEnable(0x8db9);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    color_mask_cache = -1;
    glColorMask(1, 1, 1, 1);
    lock.context->clear_color = 0xffffffffu;
    lock.context->clear_stencil = 0;
    glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
    glClearStencil(0);
    glClear(0x4500);
    glDepthMask(1);
    depth_function_cache() = GL_LEQUAL;
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_DEPTH_TEST);
    GLboolean depth_writes = 0;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &depth_writes);
    if (depth_writes == 0) {
        render_state_flags |= RenderStateFlag::depth_writes_disabled;
    }
    if (!glIsEnabled(GL_CULL_FACE)) {
        render_state_flags |= RenderStateFlag::culling_disabled;
    }
    if (glIsEnabled(GL_STENCIL_TEST)) {
        render_state_flags |= RenderStateFlag::stencil_test;
    }
    GLint depth_function = 0;
    glGetIntegerv(GL_DEPTH_FUNC, &depth_function);
    depth_function_cache() = static_cast<GLenum>(depth_function);
    if (glIsEnabled(GL_POLYGON_OFFSET_FILL)) {
        render_state_flags |= RenderStateFlag::polygon_offset;
    }
    current_light_direction() = UNSET_LIGHT_DIRECTION;
    current_light_color() = UNSET_LIGHT_COLOR;
    texture_units() = {};
    light_environment_valid() = {};
    auto& counts = active_light_counts;
    counts[0] = 0;
    reset_light_states(RendererLightState::instance().point_lights);
    counts[1] = 0;
    reset_light_states(RendererLightState::instance().spot_shadow_lights);
    counts[2] = 0;
    reset_light_states(RendererLightState::instance().spot_cookie_lights);
    counts[3] = 0;
    reset_light_states(RendererLightState::instance().spot_shadow_cookie_lights);
    counts[4] = 0;
    update_light_state_bits();
    if (active_texture_unit() != 0) {
        active_texture_unit() = 0;
        glActiveTexture(GL_TEXTURE0);
    }
    JobState job;
    create_screen_shader(job, frame_buffer_blit_shader, "result.rgb = tex0; result.a = 1;", true);
    create_screen_shader(job, border_shader, "result.rgb = 0; result.a = 1;", false);
    Renderer::initialize_device_state(window_size, size);
}

namespace {
using lowlevelshader::LowLevelShaderProgram;

using lowlevelshader::ProgramParameterBinding;

constexpr GLint NO_LOCATION = -1;

constexpr std::size_t ELEMENT_SUFFIX_SIZE = 0x80;

bool load_low_level_shader(JobState& job, ShaderType shader_type, FilePath const& path, ShaderDefines& defines, char const* text,
                           ShaderFlag const* flags, ShaderFlag program_flags, GLSLGeneratorOptions const& options, SharedResourceKey& key,
                           std::shared_ptr<GL3Shader>& shader) {
    auto const key_flags = *flags;
    if (!Renderer::build_shader_resource_key(job, shader_type == ShaderType::vertex ? ShaderStage::vertex : ShaderStage::pixel, path, defines, &key_flags,
                                             key)) {
        return true;
    }
    shader = get_shared_resource_as<GL3Shader>(key);
    if (shader != nullptr) {
        return true;
    }
    LowLevelShaderProgram program;
    auto const parse_flags = *flags;
    auto const program_type = shader_type == ShaderType::vertex ? lowlevelshader::ProgramType::vertex : lowlevelshader::ProgramType::fragment;
    lowlevelshader::LowLevelShaderParser shader_parser;
    shader_parser.add_defines(defines);
    if (!shader_parser.parse(program_type, path, static_cast<std::uint8_t>(has_flag(parse_flags, ShaderFlag::debug)), text, program)) {
        job.add_error_formatted("Error in LowLevelShaderProgram...\n%s", shader_parser.error_message.c_str());
        return true;
    }
    std::string source;
    GLSLLowLevelShaderProgramCodeGenerator generator;
    ShaderReflection reflection;
    if (!generator.generate(options, program, source, reflection)) {
        job.add_error_formatted("Error in LowLevelShaderProgram...\n%s", generator.error_message.c_str());
        log_source_dump(source);
        return true;
    }
    auto const type = shader_type == ShaderType::vertex ? GL_VERTEX_SHADER : GL_FRAGMENT_SHADER;
    auto const name = compile_shader(job, source, type, has_flag(program_flags, ShaderFlag::report_warnings));
    if (name == 0) {
        return false;
    }
    if (has_flag(program_flags, ShaderFlag::debug)) {
        if (shader_type == ShaderType::vertex) {
            auto const listing_options = ListingOption{};
            auto const numbered = numbered_source(source.c_str(), &listing_options);
            log_detail("Dump (%u)...\n%s\n..Dump\n", name, numbered.c_str());
        } else {
            log_detail("FS %u...\n", name);
            log_source_dump(source);
        }
    }
    shader = make_gl3_shader(name);
    std::swap(shader->reflection_data(), reflection);
    register_shared_resource(key, shader);
    return true;
}

void bind_samplers(GLuint program, ShaderReflection const& reflection, bool program_uniforms) {
    for (auto const& binding : reflection.bindings) {
        if (binding.type != ShaderBindingType::sampler) {
            continue;
        }
        auto const location = glGetUniformLocation(program, binding.name.c_str());
        if (location == NO_LOCATION) {
            continue;
        }
        if (program_uniforms) {
            glProgramUniform1i(program, location, binding.value);
            continue;
        }
        if (current_program != program) {
            current_program = program;
            glUseProgram(program);
        }
        glUniform1i(location, binding.value);
    }
}

std::int32_t linked_vector_count(GLuint program, ShaderUniformGroup const& group, std::string& element_name) {
    std::int32_t count = 1;
    if (group.total_vector_count < 2) {
        return count;
    }
    do {
        element_name = group.name;
        std::array<char, ELEMENT_SUFFIX_SIZE> suffix{};
        std::snprintf(suffix.data(), suffix.size(), "[%d]", count);
        element_name.append(suffix.data());
        if (glGetUniformLocation(program, element_name.c_str()) == NO_LOCATION) {
            break;
        }
        ++count;
    } while (count < group.total_vector_count);
    return count;
}

void collect_uniform_groups(std::vector<ProgramUniformGroup>& groups, GLuint program, ShaderReflection const& reflection) {
    for (auto const& group : reflection.uniform_groups) {
        auto const location = glGetUniformLocation(program, group.name.c_str());
        if (location == NO_LOCATION) {
            continue;
        }
        std::string element_name;
        auto const count = linked_vector_count(program, group, element_name);
        auto& linked = groups.emplace_back();
        linked.name = group.name;
        linked.items = group.items;
        linked.total_vector_count = group.total_vector_count;
        linked.block_name = group.block_name;
        linked.shader_type = group.shader_type;
        linked.linked_location = location;
        linked.linked_vector_count = count;
        if (count != linked.total_vector_count) {
            for (auto index = linked.items.size(); index != 0;) {
                --index;
                if (linked.items[index].uniform_array_start_index >= count) {
                    linked.items.erase(linked.items.begin() + static_cast<std::ptrdiff_t>(index));
                }
            }
        }
        if (linked.items.empty()) {
            groups.pop_back();
        }
    }
}

std::shared_ptr<GL3Program> link_low_level_program(JobState& job, std::shared_ptr<GL3Shader> const& vertex_shader,
                                                    std::shared_ptr<GL3Shader> const& fragment_shader) {
    std::array<GLuint, 2> const names = {vertex_shader->shader_name, fragment_shader->shader_name};
    ScopedSharedResourceKey program_key;
    build_shared_resource_key(program_key.key, shader_program_resource_class().name.data(), sizeof(names), names.data());
    auto result = get_shared_resource_as<GL3Program>(program_key.key);
    if (result != nullptr) {
        return result;
    }
    auto const program = glCreateProgram();
    glAttachShader(program, vertex_shader->shader_name);
    glAttachShader(program, fragment_shader->shader_name);
    std::array<ShaderReflection*, 2> const reflections = {&vertex_shader->reflection_data(), &fragment_shader->reflection_data()};
    for (auto const* reflection : reflections) {
        for (auto const& binding : reflection->bindings) {
            if (binding.type == ShaderBindingType::attribute) {
                glBindAttribLocation(program, static_cast<GLuint>(binding.value), binding.name.c_str());
            }
        }
    }
    std::vector<ProgramParameter> parameters;
    std::vector<ProgramUniformGroup> groups;
    if (!link_program(job, program)) {
        if (program != 0) {
            release_program_binding();
            glDeleteProgram(program);
        }
        return result;
    }
    auto const program_uniforms = OpenGLRenderer::instance()->capabilities.separate_shader_objects;
    auto const block_index = glGetUniformBlockIndex(program, "ubStateGlobalParams");
    if (block_index != UINT32_MAX) {
        glUniformBlockBinding(program, block_index, 0);
    }
    for (auto const* reflection : reflections) {
        bind_samplers(program, *reflection, program_uniforms);
        for (auto const& parameter : reflection->parameters) {
            switch (parameter.state) {
            case ProgramParameterBinding::matrix_projection:
            case ProgramParameterBinding::matrix_view_projection:
            case ProgramParameterBinding::matrix_previous_frame_view_projection:
            case ProgramParameterBinding::matrix_view:
            case ProgramParameterBinding::eye_to_world3:
            case ProgramParameterBinding::light_position:
            case ProgramParameterBinding::clip_plane:
            case ProgramParameterBinding::ndc_to_window_coordinate_conversion:
            case ProgramParameterBinding::shadow_matrices:
            case ProgramParameterBinding::shadow_consts:
            case ProgramParameterBinding::shadow_hq_offsets:
            case ProgramParameterBinding::view_world_position:
            case ProgramParameterBinding::user_vector:
                break;
            default:
                throw_runtime_exception("unknown global state");
            }
            auto const found = std::find_if(parameters.begin(), parameters.end(), [&](ProgramParameter const& other) {
                return other.state == parameter.state && other.register_index == parameter.register_index &&
                       other.register_count == parameter.register_count;
            });
            if (found == parameters.end()) {
                parameters.push_back(parameter);
            }
        }
        collect_uniform_groups(groups, program, *reflection);
    }
    release_program_binding();
    result = make_gl3_program(program, &vertex_shader, &fragment_shader);
    std::sort(groups.begin(), groups.end(),
              [](ProgramUniformGroup const& first, ProgramUniformGroup const& second) { return first.linked_location < second.linked_location; });
    std::swap(result->parameters, parameters);
    std::swap(result->uniform_groups, groups);
    register_shared_resource(program_key.key, result);
    return result;
}
}

std::shared_ptr<GL3Program> OpenGLRenderer::load_low_level_program(JobState& job, RenderPass const& pass, ShaderDefines& vertex_defines,
                                                                     char const* vertex_text, FilePath const& fragment_path, ShaderDefines& fragment_defines,
                                                                     ShaderFlag const* flags, char const* fragment_text) {
    auto const program_flags = *flags;
    RendererContextLock const context_lock(this);
    std::shared_ptr<GL3Program> result;
    std::shared_ptr<GL3Shader> vertex_shader;
    std::shared_ptr<GL3Shader> fragment_shader;
    ScopedSharedResourceKey vertex_key;
    ScopedSharedResourceKey fragment_key;
    GLSLGeneratorOptions const options = {.gl_version = capabilities.gl_version,
                                          .max_color_attachments = static_cast<std::uint32_t>(capabilities.max_color_attachments)};
    if (!load_low_level_shader(job, ShaderType::vertex, pass.vertex_path, vertex_defines, vertex_text, flags, program_flags, options, vertex_key.key,
                               vertex_shader)) {
        return result;
    }
    if (!load_low_level_shader(job, ShaderType::fragment, fragment_path, fragment_defines, fragment_text, flags, program_flags, options,
                               fragment_key.key, fragment_shader)) {
        return result;
    }
    if (vertex_shader == nullptr || fragment_shader == nullptr) {
        return result;
    }
    result = link_low_level_program(job, vertex_shader, fragment_shader);
    return result;
}

namespace {
constexpr std::int32_t MIRROR_TEXTURE_SLOT = 0x2f;

constexpr auto mirror_texture_draw_flags = DynamicVertexFlag::position | DynamicVertexFlag::first_texcoord_two;

constexpr auto border_draw_flags = DynamicVertexFlag::position;

struct SavedMatrices {
    Matrix4x4<float> projection;
    Matrix4x3rm<float> view;
    bool view_is_similarity = false;
};

void save_matrices(SavedMatrices& saved) {
    Renderer::current_projection_matrix(&saved.projection);
    Renderer::current_view_matrix(&saved.view, &saved.view_is_similarity);
}

void restore_matrices(SavedMatrices const& saved) {
    Renderer::set_current_matrices(&saved.projection, &saved.view, saved.view_is_similarity ? CurrentMatricesFlag::model_view_is_similarity : CurrentMatricesFlag{});
}
}

void OpenGLRenderer::set_window_matrices(float width, float height) {
    Matrix4x3rm<float> view;
    half_texel_view_matrix(&view);
    Matrix4x4<float> projection;
    set_orthographic_projection(projection, 0.0f, width, 0.0f, height, -1.0f, 1.0f);
    Renderer::set_current_matrices(&projection, &view, CurrentMatricesFlag::model_view_is_similarity);
}

void OpenGLRenderer::textured_vertex(DynamicDraw* draw, float u, float v, float x, float y) {
    draw->first_texcoord = {u, v, 0.0f, 1.0f};
    draw->vertex(x, y, 0.0f);
}

void OpenGLRenderer::border_quad(DynamicDraw* draw, float left, float bottom, float right, float top) {
    draw->vertex(left, bottom, 0.0f);
    draw->vertex(right, bottom, 0.0f);
    draw->vertex(right, top, 0.0f);
    draw->vertex(left, top, 0.0f);
}

void OpenGLRenderer::draw_borders(RendererContext* context, gui::Rect const& rectangle, std::int32_t width, std::int32_t height) {
    auto* const shader = border_shader.get();
    if (shader == nullptr) {
        return;
    }
    auto const flags = border_draw_flags;
    auto* const draw = begin_dynamic_draw(context, shader, &flags);
    SavedMatrices saved;
    save_matrices(saved);
    auto const window_width = static_cast<float>(width);
    auto const window_height = static_cast<float>(height);
    set_window_matrices(window_width, window_height);
    draw->begin_primitives(DynamicPrimitiveType::quads);
    if (rectangle.x >= 1 && height >= 1) {
        border_quad(draw, 0.0f, 0.0f, static_cast<float>(rectangle.x), window_height);
    }
    auto const right = rectangle.x + rectangle.width;
    if (width > right && height >= 1) {
        border_quad(draw, static_cast<float>(right), 0.0f, window_width, window_height);
    }
    if (rectangle.y >= 1 && width >= 1) {
        border_quad(draw, 0.0f, 0.0f, window_width, static_cast<float>(rectangle.y));
    }
    auto const top = rectangle.y + rectangle.height;
    if (height > top && width >= 1) {
        border_quad(draw, 0.0f, static_cast<float>(top), window_width, window_height);
    }
    draw->end_primitives();
    restore_matrices(saved);
    end_dynamic_draw(draw);
}

void OpenGLRenderer::draw_frame_buffer_texture(RendererContext* context, GLFrameBuffer* frame_buffer, gui::Rect const& viewport,
                                               gui::Rect const& rectangle) {
    auto const viewport_height = viewport.height;
    if (viewport_height < 1 || rectangle.width < 1 || rectangle.height < 1) {
        return;
    }
    auto const& texture_pointer = frame_buffer->textures[0];
    auto const* const texture = texture_pointer.get();
    if (texture == nullptr) {
        log_warning("renderFrameBufferToDefaultBuf: fb has no tex\n");
        return;
    }
    auto* const shader = frame_buffer_blit_shader.get();
    if (shader == nullptr) {
        return;
    }
    auto const texture_width = texture->size.width;
    auto const texture_height = texture->size.height;
    auto const width_scale = static_cast<float>(texture_width);
    auto const viewport_x = viewport.x;
    auto const viewport_y = viewport.y;
    auto const viewport_width = viewport.width;
    auto const right_u = static_cast<float>(viewport_x + viewport_width) / width_scale;
    auto const height_scale = static_cast<float>(texture_height);
    auto const bottom_v = static_cast<float>(viewport_y) / height_scale;
    auto const flags = mirror_texture_draw_flags;
    auto* const draw = begin_dynamic_draw(context, shader, &flags);
    SavedMatrices saved;
    save_matrices(saved);
    auto const& window = back_buffer_size();
    set_window_matrices(static_cast<float>(window.width), static_cast<float>(window.height));
    set_global_texture(MIRROR_TEXTURE_SLOT, texture_pointer);
    draw->begin_primitives(DynamicPrimitiveType::triangle_strip);
    auto const left_u = static_cast<float>(viewport_x) / width_scale;
    auto const left = static_cast<float>(rectangle.x);
    auto const bottom = static_cast<float>(rectangle.y);
    textured_vertex(draw, left_u, bottom_v, left, bottom);
    auto const right = static_cast<float>(rectangle.x + rectangle.width);
    textured_vertex(draw, right_u, bottom_v, right, bottom);
    auto const top_v = static_cast<float>(viewport_y + viewport_height) / height_scale;
    auto const top = static_cast<float>(rectangle.y + rectangle.height);
    textured_vertex(draw, left_u, top_v, left, top);
    textured_vertex(draw, right_u, top_v, right, top);
    draw->end_primitives();
    restore_matrices(saved);
    end_dynamic_draw(draw);
    release_global_textures(MIRROR_TEXTURE_SLOT, 1);
}

namespace {
gui::Size frame_buffer_size(GLFrameBuffer const* frame_buffer) {
    if (frame_buffer != nullptr) {
        return {.width = frame_buffer->width, .height = frame_buffer->height};
    }
    auto const& window = back_buffer_size();
    return {.width = window.width, .height = window.height};
}
}

PixelFormat OpenGLRenderer::first_color_format(GLFrameBuffer const* frame_buffer) {
    if (auto const* buffer = frame_buffer->render_buffers[0].get(); buffer != nullptr) {
        return buffer->format;
    }
    if (auto const* texture = frame_buffer->textures[0].get(); texture != nullptr) {
        return texture->format;
    }
    return PixelFormat::none;
}

bool OpenGLRenderer::needs_resolve(std::int32_t source_samples, std::int32_t target_samples, gui::Size const& source_size,
                                   gui::Size const& target_size, GLuint source_name, GLuint target_name) {
    if (source_samples < 1) {
        return false;
    }
    if (source_samples != target_samples && target_samples > 0) {
        return true;
    }
    return source_size.width != target_size.width || source_size.height != target_size.height || (source_name == 0) != (target_name == 0);
}

std::int32_t OpenGLRenderer::sample_count(GLFrameBuffer const* frame_buffer) {
    if (frame_buffer != nullptr) {
        return frame_buffer->sample_count;
    }
    std::int32_t samples = 0;
    get_integer(RendererInteger::multisample_mode, &samples);
    return samples;
}

IntrusivePointer<GLFrameBuffer> OpenGLRenderer::resolve_samples(GLFrameBuffer const* source, gui::Size const& size, GLuint source_name) {
    auto const format = source != nullptr ? first_color_format(source) : back_buffer_format;
    auto const srgb = source != nullptr && source->first_color_srgb;
    auto const buffer =
        create_render_buffer(format, srgb, &size, 0);
    if (buffer == nullptr) {
        return {};
    }
    FrameBufferElement const element = {.slot = FrameBufferSlot::color0, .type = FrameBufferElementType::render_buffer, .render_buffer = buffer};
    IntrusivePointer<GLFrameBuffer> resolved(static_cast<GLFrameBuffer*>(build_frame_buffer(FrameBufferUsage::mirror_resolve, 1, &element).release_ownership()));
    if (resolved != nullptr) {
        bind_framebuffer(GL_READ_FRAMEBUFFER, source_name);
        bind_framebuffer(GL_DRAW_FRAMEBUFFER, resolved->framebuffer_name);
        blit_framebuffer(0, 0, size.width, size.height, 0, 0, size.width, size.height, 0x4000, GL_LINEAR);
    }
    return resolved;
}

void OpenGLRenderer::blit_frame_buffer(RendererContext* context, GLFrameBuffer* source, GLFrameBuffer* target, std::int32_t x, std::int32_t y,
                                       std::int32_t width, std::int32_t height, std::array<std::int32_t, 2> const* destination, bool restore_target) {
    if (!capabilities.framebuffer_blit || !capabilities.framebuffer_object) {
        return;
    }
    auto const source_samples = sample_count(source);
    auto const source_size = frame_buffer_size(source);
    auto read_name = source != nullptr ? source->framebuffer_name : 0;
    if (target != nullptr) {
        target->unused_slot_twelve();
    }
    auto const target_samples = sample_count(target);
    auto const target_size = frame_buffer_size(target);
    auto const draw_name = target != nullptr ? target->framebuffer_name : 0;
    IntrusivePointer<GLFrameBuffer> resolved;
    if (needs_resolve(source_samples, target_samples, source_size, target_size, read_name, draw_name)) {
        resolved = resolve_samples(source, source_size, read_name);
        if (resolved != nullptr) {
            read_name = resolved->framebuffer_name;
        }
    }
    bind_framebuffer(GL_READ_FRAMEBUFFER, read_name);
    bind_framebuffer(GL_DRAW_FRAMEBUFFER, draw_name);
    auto const source_top = source_size.height - y;
    auto const target_left = (*destination)[0];
    auto const target_top = target_size.height - (*destination)[1];
    blit_framebuffer(x, source_top - height, x + width, source_top, target_left, target_top - height, target_left + width, target_top, 0x4000,
                     GL_NEAREST);
    auto const current = bound_framebuffer;
    if (!restore_target) {
        if (read_name != current || draw_name != current) {
            bind_framebuffer(GL_FRAMEBUFFER, current);
        }
        return;
    }
    if (current != 0) {
        auto const& window = back_buffer_size();
        ViewportRectangle const full_window = {.x = 0, .y = 0, .width = window.width, .height = window.height};
        RenderTargetClear const clear_buffers{};
        context->set_render_target(nullptr, &full_window, &clear_buffers);
        return;
    }
    if (read_name != 0) {
        bind_framebuffer(GL_READ_FRAMEBUFFER, 0);
    }
    if (draw_name != 0) {
        bind_framebuffer(GL_DRAW_FRAMEBUFFER, 0);
    }
}

void OpenGLRenderer::draw_mirror(RendererContext* context, GLFrameBuffer* frame_buffer, MirrorMode mode, gui::Rect const& viewport) {
    auto const frame_height = frame_buffer->height;
    auto const& window = back_buffer_size();
    auto const window_height = window.height;
    gui::Rect rectangle;
    auto draws_borders = false;
    if (mode == MirrorMode::left_eye) {
        rectangle = {.x = 0, .y = 0, .width = window.width / 2, .height = window_height};
    } else if (mode == MirrorMode::right_eye) {
        auto const half_width = window.width / 2;
        rectangle = {.x = half_width, .y = 0, .width = half_width, .height = window_height};
    } else if (mode == MirrorMode::stretched) {
        gui::Size const content = {.width = frame_buffer->width, .height = frame_height};
        window.fit_viewport(&rectangle, &content, true);
    } else {
        gui::Size const content = {.width = frame_buffer->width, .height = frame_height};
        if (!window.fit_scaled_viewport(&rectangle, &content)) {
            window.fit_viewport(&rectangle, &content, false);
            auto const covers_window = rectangle.y <= 0 && rectangle.x <= 0 && rectangle.x + rectangle.width >= window.width &&
                                       rectangle.y + rectangle.height >= window.height;
            draws_borders = !covers_window;
        }
    }
    auto draws_texture = true;
    if (viewport.width == rectangle.width && viewport.height == rectangle.height) {
        std::array<std::int32_t, 2> const destination = {rectangle.x, window_height - (viewport.height + rectangle.y)};
        blit_frame_buffer(context, frame_buffer, nullptr, viewport.x, frame_height - (viewport.height + viewport.y), viewport.width,
                          viewport.height, &destination, true);
        if (!draws_borders) {
            return;
        }
        draws_texture = false;
    }
    auto const previous_target = IntrusivePointer<FrameBuffer>::retained(context->get_render_target());
    std::int32_t border_width = 0;
    std::int32_t border_height = 0;
    if (previous_target != nullptr) {
        ViewportRectangle const full_window = {.x = 0, .y = 0, .width = window.width, .height = window.height};
        border_height = window.height;
        border_width = window.width;
        RenderTargetClear const clear_buffers{};
        context->set_render_target(nullptr, &full_window, &clear_buffers);
    } else {
        border_height = window.height;
        border_width = window.width;
    }
    if (draws_texture && viewport.width > 0) {
        draw_frame_buffer_texture(context, frame_buffer, viewport, rectangle);
    }
    if (draws_borders) {
        draw_borders(context, rectangle, border_width, border_height);
    }
}

namespace {
constexpr std::uint32_t NO_CONVENTIONS = 0;
}

bool OpenGLRenderer::flush_context(RendererContext* context) {
    return static_cast<GLRendererContext*>(context)->flush();
}

void OpenGLRenderer::present_context(RendererContext* context) {
    static_cast<GLRendererContext*>(context)->present();
}

void OpenGLRenderer::get_integer(RendererInteger type, std::int32_t* value) const {
    auto const modern = modern_profile;
    switch (type) {
    case RendererInteger::maximum_texture_units:
        *value = capabilities.max_texture_image_units;
        return;
    case RendererInteger::maximum_texture_size:
        *value = capabilities.max_texture_size;
        return;
    case RendererInteger::maximum_primitive_count:
        *value = INT32_MAX;
        return;
    case RendererInteger::maximum_cube_map_size:
        *value = capabilities.max_cube_map_texture_size;
        return;
    case RendererInteger::maximum_array_layers:
        glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, value);
        return;
    case RendererInteger::maximum_anisotropy:
        *value = capabilities.max_texture_max_anisotropy;
        return;
    case RendererInteger::maximum_varying_vectors:
        *value = modern ? capabilities.max_varying_vectors : 10;
        return;
    case RendererInteger::opengl_version:
        *value = capabilities.gl_version;
        return;
    case RendererInteger::maximum_color_attachments:
        *value = modern ? capabilities.max_color_attachments : 1;
        return;
    default:
        Renderer::get_integer(type, value);
        return;
    }
}

void OpenGLRenderer::get_vector(RendererVector type, float* value) const {
    if (type == RendererVector::half_texel_view_offset) {
        value[0] = 0;
        value[1] = 0;
        return;
    }
    if (type == RendererVector::pixel_center_offset) {
        value[0] = 0.5f;
        value[1] = 0.5f;
        return;
    }
    Renderer::get_vector(type, value);
}

void OpenGLRenderer::get_name(RendererName type, std::string* name) const {
    if (type == RendererName::device) {
        *name = renderer_description();
        return;
    }
    if (type != RendererName::full && type != RendererName::short_name) {
        Renderer::get_name(type, name);
        return;
    }
    if (type == RendererName::full) {
        name->assign("OpenGL");
        if (capabilities.version == nullptr) {
            return;
        }
        std::string const version_text = capabilities.version;
        auto const separator = version_text.find(' ');
        name->append(" ").append(version_text.substr(0, separator));
        if (separator != std::string::npos) {
            name->append(" (").append(version_text.substr(separator + 1)).append(")");
        }
        return;
    }
    if (!modern_profile || renderer_class > OpenGLRendererClass::opengl_3_3) {
        name->assign("OpenGL");
        return;
    }
    switch (renderer_class) {
    case OpenGLRendererClass::none:
        name->clear();
        return;
    case OpenGLRendererClass::opengl_4_4:
        name->assign("OpenGL 4.4");
        return;
    case OpenGLRendererClass::opengl_4_1:
        name->assign("OpenGL 4.1");
        return;
    case OpenGLRendererClass::opengl_4_0:
        name->assign("OpenGL 4.0");
        return;
    default:
        name->assign("OpenGL 3.3");
        return;
    }
}

void OpenGLRenderer::set_frame_logging(std::uint32_t const*) {}

FrameLatencyMode OpenGLRenderer::set_frame_latency_mode(FrameLatencyMode mode) {
    auto& stored = frame_latency_mode();
    auto const previous = stored;
    stored = mode;
    return previous;
}

OpenGLRenderer::OpenGLRenderer() : Renderer(&NO_CONVENTIONS), capabilities(true) {
    renderer_class = OpenGLRendererClass::none;
    auto& flags = RendererStaticFlags::instance();
    flags.frame_logging_supported = true;
    flags.core_profile_context = true;
    OpenGLRenderer::instance() = this;
    back_buffer_format = PixelFormat::none;
    modern_profile = true;
}

bool OpenGLRenderer::init(RendererFeatures const* features, VirtualRealityDevice* display) {
    auto const initialized = Renderer::init(features, display);
    active_texture_unit() = 0;
    bound_array_buffer() = 0;
    bound_element_buffer = 0;
    bound_framebuffer = 0;
    current_program = 0;
    current_render_target() = nullptr;
    apple_frame_fences = {};
    apple_frame_fence_index = 0;
    frame_fences = {};
    frame_fence_index = 0;
    frame_latency_mode() = FrameLatencyMode::none;
    return initialized;
}

void OpenGLRenderer::deinit() {
    Renderer::deinit();
    capabilities.vendor_id = Vendor::unknown;
    capabilities.default_on_flag = false;
    capabilities.vendor = nullptr;
    capabilities.version = nullptr;
    capabilities.renderer = nullptr;
}

std::uint32_t OpenGLRenderer::gpu_processing_flags() const {
    return 0;
}

bool OpenGLRenderer::is_software_renderer() {
    capabilities.detect_vendor();
    return std::strcmp(capabilities.renderer, "GDI Generic") == 0;
}

void OpenGLRenderer::resize_back_buffer(BackBufferSize const* size, std::int32_t resize_type) {
    auto& stored = back_buffer_size();
    stored = *size;
    renderer_listener()->on_resize(stored.width, stored.height, resize_type);
}

void OpenGLRenderer::render_frame(VirtualRealityDevice* display) {
    renderer_listener()->update();
    {
        RendererContextLock const context_lock(this);
        renderer_listener()->render(context_lock.context);
        if (display != nullptr) {
            if (mirror_texture != nullptr) {
                draw_mirror(context_lock.context, mirror_texture.get(), MirrorMode::stretched, mirror_viewport());
                mirror_texture.reset();
            }
            if (flush_context(context_lock.context)) {
                present_context(context_lock.context);
            }
            display->after_present();
        } else if (flush_context(context_lock.context)) {
            present_context(context_lock.context);
        }
    }
    renderer_listener()->finish_frame();
}

void OpenGLRenderer::release_resources() {
    border_shader.reset();
    frame_buffer_blit_shader.reset();
    call_pre_destroy_callback();
}

OpenGLRenderer::~OpenGLRenderer() {
    OpenGLRenderer::instance() = nullptr;
}

std::unique_ptr<OcclusionQuery> OpenGLRenderer::create_occlusion_query(QueryType type) {
    RendererContextLock const context_lock(this);
    OwnedOcclusionQuery created;
    GLuint name = 0;
    glGenQueries(1, &name);
    if (name != 0) {
        created = std::make_unique<GLOcclusionQuery>(type, name);
    }
    return created;
}

std::shared_ptr<IndexBuffer> OpenGLRenderer::create_index_buffer(bool pooled) {
    std::shared_ptr<GLIndexBuffer> result;
    RendererContextLock const context_lock(OpenGLRenderer::instance());
    result = std::make_shared<GLIndexBuffer>(pooled);
    return result;
}

OpenGLRenderer*& OpenGLRenderer::instance() {
    static OpenGLRenderer* renderer = nullptr;
    return renderer;
}

GLint OpenGLRenderer::wrap_mode(TextureFlag flags, TextureFlag clamp_flag) {
    return has_flag(flags, clamp_flag) ? GL_CLAMP_TO_EDGE : GL_REPEAT;
}

void OpenGLRenderer::report_image_format(char const* prefix, PixelFormat format) {
    std::string message = prefix;
    message += pixel_format_name(format);
    Tools::intern_error(message.c_str());
}

void OpenGLRenderer::require_modern_profile(char const* message) const {
    if (!modern_profile) {
        Tools::intern_error(message);
    }
}

bool OpenGLRenderer::depth_upload_failed(GLenum target, GLenum internal_format, GLsizei width, GLsizei height) {
    glTexImage2D(target, 0, static_cast<GLint>(internal_format), width, height, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    return glGetError() != 0;
}

void OpenGLRenderer::log_depth_fallback(char const* message) {
    leveled_log()(LogLevel::detail, "%s", message);
}

void OpenGLRenderer::upload_depth(GLenum target, GLenum internal_format, TextureImage const* image) const {
    auto const width = image->size.width;
    auto const height = image->size.height;
    auto fallback_format = GL_DEPTH_COMPONENT;
    if (internal_format == GL_DEPTH_COMPONENT16) {
        if (!depth_upload_failed(target, GL_DEPTH_COMPONENT16, width, height)) {
            return;
        }
        log_depth_fallback("createTexture: Depth texture with 16Bit depth component not supported, trying default...\n");
    } else if (internal_format == GL_DEPTH_COMPONENT24) {
        if (!depth_upload_failed(target, GL_DEPTH_COMPONENT24, width, height)) {
            return;
        }
        log_depth_fallback("createTexture: Depth texture with 24Bit depth component not supported, trying 32Bit...\n");
        if (!depth_upload_failed(target, GL_DEPTH_COMPONENT32, width, height)) {
            return;
        }
        log_depth_fallback("createTexture: Depth texture with 32Bit depth component not supported, trying default...\n");
    } else if (internal_format == GL_DEPTH_COMPONENT32) {
        if (!depth_upload_failed(target, GL_DEPTH_COMPONENT32, width, height)) {
            return;
        }
        log_depth_fallback("createTexture: Depth texture with 32Bit depth component not supported, trying 24Bit...\n");
        if (!depth_upload_failed(target, GL_DEPTH_COMPONENT24, width, height)) {
            return;
        }
        log_depth_fallback("createTexture: Depth texture with 24Bit depth component not supported, trying default...\n");
    } else if (internal_format == GL_DEPTH_COMPONENT32F) {
        if (!modern_profile && !capabilities.depth_buffer_float) {
            Tools::intern_error("createTexture: Depth texture with D32F format not supported by hardware");
        }
        fallback_format = GL_DEPTH_COMPONENT32F;
    } else if (internal_format == GL_DEPTH24_STENCIL8) {
        Tools::intern_error("createTexture: Depth texture with D24S8 format not supported yet");
    }
    if (depth_upload_failed(target, fallback_format, width, height)) {
        Tools::intern_error("createTexture: Cannot create any kind of depth texture");
    }
}

std::shared_ptr<VertexBuffer> OpenGLRenderer::create_shader_vertex_buffer(VertexFormat const* format, VertexBufferUsage const* usage) {
    std::shared_ptr<GLVertexBuffer> result;
    RendererContextLock const context_lock(OpenGLRenderer::instance());
    auto const usage_flags = *usage;
    result = std::make_shared<GLVertexBuffer>(format, &usage_flags);
    return result;
}

namespace {
constexpr std::size_t ENUM_NAME_BUFFER_SIZE = 0x38;

struct RenderBufferFormat {
    GLenum internal_format = 0;
    bool depth = false;
};

std::optional<RenderBufferFormat> render_buffer_format(OpenGLRenderer const& renderer, PixelFormat format, bool srgb) {
    switch (format) {
    case PixelFormat::bgr5x1:
        return RenderBufferFormat{.internal_format = 0x8050};
    case PixelFormat::bgr5a1:
        return RenderBufferFormat{.internal_format = 0x8057};
    case PixelFormat::rgbx8:
        return RenderBufferFormat{.internal_format = srgb ? 0x8c41u : 0x8051u};
    case PixelFormat::rgba8:
        return RenderBufferFormat{.internal_format = srgb ? 0x8c43u : 0x8058u};
    case PixelFormat::rgb10a2:
        return RenderBufferFormat{.internal_format = 0x8059};
    case PixelFormat::rg16_float:
        return RenderBufferFormat{.internal_format = 0x822f};
    case PixelFormat::rgba16_float:
        return RenderBufferFormat{.internal_format = 0x881a};
    case PixelFormat::r32_float:
        return RenderBufferFormat{.internal_format = 0x822e};
    case PixelFormat::rg32_float:
        return RenderBufferFormat{.internal_format = 0x8230};
    case PixelFormat::rgba32_float:
        return RenderBufferFormat{.internal_format = 0x8814};
    case PixelFormat::depth16:
        return RenderBufferFormat{.internal_format = 0x81a5, .depth = true};
    case PixelFormat::depth24:
        return RenderBufferFormat{.internal_format = 0x81a6, .depth = true};
    case PixelFormat::depth32_float:
        if (!renderer.capabilities.depth_buffer_float) {
            log_leveled(LogLevel::detail, "%s", "createRenderBuffer: required extension (ARB_depth_buffer_float) not supported!\n");
            return std::nullopt;
        }
        return RenderBufferFormat{.internal_format = 0x8cac, .depth = true};
    case PixelFormat::depth24_stencil8:
        if (!renderer.modern_profile && !renderer.capabilities.packed_depth_stencil) {
            log_leveled(LogLevel::detail, "%s", "createRenderBuffer: depth24_stencil8 not supported!\n");
            return std::nullopt;
        }
        return RenderBufferFormat{.internal_format = 0x88f0, .depth = true};
    default:
        log_leveled(LogLevel::detail, "%s", "createRenderBuffer: unsupported pixel format!\n");
        return std::nullopt;
    }
}
}

std::shared_ptr<RenderBuffer> OpenGLRenderer::created_render_buffer(PixelFormat pixel_format, bool srgb, gui::Size const* size, std::uint8_t msaa) {
    std::shared_ptr<RenderBuffer> result;
    if (!validate_render_buffer_parameters(pixel_format, srgb, size, msaa)) {
        return result;
    }
    if (is_multisample(msaa) && !capabilities.framebuffer_multisample) {
        return result;
    }
    auto const format = render_buffer_format(*this, pixel_format, srgb);
    if (!format || !capabilities.framebuffer_object) {
        return result;
    }
    GLuint name = 0;
    glGenRenderbuffers(1, &name);
    if (name == 0) {
        return result;
    }
    glBindRenderbuffer(GL_RENDERBUFFER, name);
    glGetError();
    if (!is_multisample(msaa)) {
        glRenderbufferStorage(GL_RENDERBUFFER, format->internal_format, size->width, size->height);
    } else {
        std::int32_t samples = msaa;
        get_integer(RendererInteger::multisample_samples, &samples);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, format->internal_format, size->width, size->height);
    }
    auto const color_format_supported = [name] {
        GLuint framebuffer = 0;
        glGenFramebuffers(1, &framebuffer);
        if (framebuffer == 0) {
            return true;
        }
        auto const previous = bound_framebuffer;
        bind_framebuffer_name(framebuffer);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, 0x8ce0, GL_RENDERBUFFER, name);
        auto const status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        bind_framebuffer_name(previous);
        glDeleteFramebuffers(1, &framebuffer);
        return status != GL_FRAMEBUFFER_UNSUPPORTED;
    };
    auto const error = glGetError();
    auto const supported = error == 0 && (format->depth || color_format_supported());
    if (!supported) {
        std::array<char, ENUM_NAME_BUFFER_SIZE> buffer{};
        auto const* enum_name = gl_enum_name(format->internal_format, false);
        if (enum_name == nullptr) {
            std::snprintf(buffer.data(), buffer.size(), "0x%X", format->internal_format);
            enum_name = buffer.data();
        }
        log_notice("createRenderBuffer: internal format not supported: %s\n", enum_name);
    }
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    if (!supported) {
        glDeleteRenderbuffers(1, &name);
        return result;
    }
    BitmapSize const buffer_size = {.width = size->width, .height = size->height};
    result = std::make_shared<GLRenderBuffer>(name, pixel_format, &buffer_size, msaa, srgb);
    return result;
}

std::shared_ptr<RenderBuffer> OpenGLRenderer::create_render_buffer(PixelFormat format, bool srgb, gui::Size const* size, std::uint8_t msaa) {
    RendererContextLock const lock(this);
    return created_render_buffer(format, srgb, size, msaa);
}

IntrusivePointer<FrameBuffer> OpenGLRenderer::create_frame_buffer(FrameBufferUsage usage) {
    IntrusivePointer<GLFrameBuffer> result;
    if (!capabilities.framebuffer_object) {
        return result;
    }
    RendererContextLock const lock(this);
    GLuint name = 0;
    glGenFramebuffers(1, &name);
    if (name != 0) {
        result.reset(new GLFrameBuffer(usage, name));
    } else {
        log_warning("WARNING: Error while creating framebuffer object\n");
    }
    return result;
}
}

namespace engine {
namespace opengl {
IntrusivePointer<RenderPassObject> OpenGLRenderer::create_render_pass_object(RenderPassState const& state) {
    return IntrusivePointer<RenderPassObject>(new RenderPassObject(state));
}
}
}
