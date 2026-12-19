
#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/opengl/default_framebuffer.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl_tools.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace engine::opengl {
namespace {
constexpr std::uint16_t MINIMUM_CORE_VERSION = 0x303;

constexpr std::int32_t FALLBACK_MAX_TEXTURE_SIZE = 64;

constexpr std::int32_t DEFAULT_MAX_VARYING_VECTORS = 0xf;

constexpr std::size_t EXTENSION_FORMAT_CAPACITY = 0x20;

constexpr std::int32_t READ_PIXELS_EXTENT_LIMIT = 0x100;

constexpr std::int32_t READ_PIXELS_MEASURED_READS = 40;

enum class GLParameter : GLenum {
    max_texture_size = 0xd33,
    pack_alignment = 0xd05,
    max_texture_lod_bias = 0x84fd,
    max_texture_max_anisotropy = 0x84ff,
    max_cube_map_texture_size = 0x851c,
    max_elements_vertices = 0x80e8,
    max_elements_indices = 0x80e9,
    max_vertex_attributes = 0x8869,
    max_array_texture_layers = 0x88ff,
    max_3d_texture_size = 0x8073,
    max_texture_coordinates = 0x8871,
    max_texture_image_units = 0x8872,
    max_fragment_uniform_components = 0x8b49,
    max_vertex_uniform_components = 0x8b4a,
    max_varying_floats = 0x8b4b,
    max_vertex_texture_image_units = 0x8b4c,
    max_combined_texture_image_units = 0x8b4d,
    max_varying_vectors = 0x8dfc,
    max_color_attachments = 0x8cdf,
    max_samples = 0x8d57,
    max_color_texture_samples = 0x910e,
    max_depth_texture_samples = 0x910f,
    max_uniform_buffer_bindings = 0x8a2f,
    max_uniform_block_size = 0x8a30,
    max_vertex_uniform_blocks = 0x8a2b,
    max_fragment_uniform_blocks = 0x8a2d,
};

void log_message(char const* text) {
    leveled_log()(LogLevel::system, "%s", text);
}

GLint get_integer(GLParameter parameter, GLint* value) {
    glGetIntegerv(static_cast<GLenum>(parameter), value);
    return *value;
}

void log_integer(GLParameter parameter, char const* format) {
    GLint value = 0;
    get_integer(parameter, &value);
    log_at_level(LogLevel::system)(format, value);
}

std::uint16_t parse_version(char const* text) {
    std::uint32_t major = 0;
    std::uint32_t minor = 0;
    auto after_dot = false;
    for (auto const* cursor = text; *cursor != 0; ++cursor) {
        auto const character = static_cast<unsigned char>(*cursor);
        auto const digit = static_cast<std::uint8_t>(character - '0');
        if (digit > 9) {
            if (character != '.' || after_dot) {
                break;
            }
            after_dot = true;
            continue;
        }
        if (after_dot) {
            minor = digit;
            break;
        }
        major = major * 10 + digit;
    }
    major = major < UINT8_MAX ? major : UINT8_MAX;
    minor = minor < UINT8_MAX ? minor : UINT8_MAX;
    return static_cast<std::uint16_t>(minor | major << 8);
}
}

void OpenGLCapabilities::log_extensions() const {
    if (core_profile) {
        GLint count = 0;
        glGetIntegerv(GL_NUM_EXTENSIONS, &count);
        if (count < 1) {
            leveled_log()(LogLevel::detail, "%s", "No GL-Extensions found\n");
            return;
        }
        leveled_log()(LogLevel::detail, "%s", "GL-Extensions found:\n");
        for (GLint index = 0; index < count; ++index) {
            log_at_level(LogLevel::system)("%s\n", glGetStringi(GL_EXTENSIONS, static_cast<GLuint>(index)));
        }
        return;
    }
    auto const* cursor = reinterpret_cast<char const*>(glGetString(GL_EXTENSIONS));
    if (cursor == nullptr) {
        leveled_log()(LogLevel::detail, "%s", "No GL-Extensions found\n");
        return;
    }
    leveled_log()(LogLevel::detail, "%s", "GL-Extensions found:\n");
    auto const length = static_cast<std::int64_t>(std::strlen(cursor));
    if (length >= 1) {
        auto const* const end = cursor + length;
        do {
            auto const token_length = std::strcspn(cursor, " ");
            std::array<char, EXTENSION_FORMAT_CAPACITY> format;
            std::snprintf(format.data(), format.size(), "%%.%zus\n", token_length);
            log_at_level(LogLevel::detail)(format.data(), cursor);
            cursor = cursor + token_length + 1;
        } while (cursor < end);
    }
    leveled_log()(LogLevel::detail, "%s", "\n");
}

void OpenGLCapabilities::query_core_limits() {
    max_varying_vectors = DEFAULT_MAX_VARYING_VECTORS;
    if (extension_supported("GL_ARB_ES2_compatibility")) {
        get_integer(GLParameter::max_varying_vectors, &max_varying_vectors);
        log_at_level(LogLevel::system)("GL_MAX_VARYING_VECTORS: %d\n", max_varying_vectors);
    }
    get_integer(GLParameter::max_array_texture_layers, &max_array_texture_layers);
    log_at_level(LogLevel::system)("GL_MAX_ARRAY_TEXTURE_LAYERS: %d\n", max_array_texture_layers);
    get_integer(GLParameter::max_3d_texture_size, &max_3d_texture_size);
    log_at_level(LogLevel::system)("GL_MAX_3D_TEXTURE_SIZE: %d\n", max_3d_texture_size);
    log_integer(GLParameter::max_vertex_attributes, "GL_MAX_VERTEX_ATTRIBS: %d\n");
}

void OpenGLCapabilities::initialize_buffer_storage() {
    if (gl_version >= 0x402) {
        log_message("GL 4.2 memory_barrier installed.\n");
        if (gl_version > 0x403) {
            log_message("GL 4.4 buffer_storage installed.\n");
            buffer_storage = true;
            return;
        }
    }
    if (extension_supported("GL_ARB_buffer_storage")) {
        log_message("GL_ARB_buffer_storage installed.\n");
        buffer_storage = true;
    }
}

void OpenGLCapabilities::initialize_separate_shader_objects() {
    if (gl_version > 0x400 || extension_supported("GL_ARB_separate_shader_objects")) {
        separate_shader_objects = true;
        log_message("Separate shader objects functions installed\n");
    }
}

void OpenGLCapabilities::query_texture_unit_limits() {
    glGetError();
    log_at_level(LogLevel::system)("GL_MAX_TEXTURE_SIZE: %d\n", max_texture_size);
    if (max_cube_map_texture_size != 0) {
        log_at_level(LogLevel::system)("GL_MAX_CUBE_MAP_TEXTURE_SIZE_ARB: %d\n", max_cube_map_texture_size);
    }
    if (core_profile) {
        max_combined_texture_image_units = 0;
        get_integer(GLParameter::max_combined_texture_image_units, &max_combined_texture_image_units);
        if (glGetError() == GL_INVALID_ENUM) {
            max_texture_image_units = 0;
        } else {
            log_at_level(LogLevel::system)("GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS: %d\n", max_combined_texture_image_units);
        }
    }
    get_integer(GLParameter::max_texture_image_units, &max_texture_image_units);
    if (glGetError() == GL_INVALID_ENUM) {
        max_texture_image_units = 0;
    } else {
        log_at_level(LogLevel::system)("GL_MAX_TEXTURE_IMAGE_UNITS_ARB: %d\n", max_texture_image_units);
    }
}

void OpenGLCapabilities::initialize_defaults() {
    *this = OpenGLCapabilities(core_profile);
}

OpenGLCapabilities::OpenGLCapabilities(bool core) : core_profile(core) {
}

void OpenGLCapabilities::initialize_texture_compression() {
    if (!core_profile) {
        return;
    }
    texture_compression = true;
}

void OpenGLCapabilities::initialize_texture_features() {
    s3tc_texture_compression =
        texture_compression && extension_supported("GL_EXT_texture_compression_s3tc");
    log_message(s3tc_texture_compression ? "S3 Texture Compression found\n" : "S3 Texture Compression not found\n");
    if (gl_version > 0x103 || extension_supported("GL_EXT_texture_lod_bias")) {
        log_message("texture_lod_bias found\n");
        texture_lod_bias = true;
    }
    if (gl_version > 0x101) {
        bgra = true;
    } else {
        bgra = extension_supported("GL_EXT_bgra");
    }
    auto query_cube_map = core_profile;
    if (!query_cube_map) {
        if (gl_version > 0x101) {
            log_message("Using GL1.2 separate specular color.\n");
            separate_specular_color = true;
        } else if (extension_supported("GL_EXT_separate_specular_color")) {
            log_message("Using separate specular color EXT.\n");
            separate_specular_color = true;
        }
        query_cube_map = core_profile || extension_supported("GL_ARB_texture_cube_map");
    }
    if (query_cube_map) {
        max_cube_map_texture_size = 0;
        if (get_integer(GLParameter::max_cube_map_texture_size, &max_cube_map_texture_size) >= 1) {
            log_message("Cube map installed!\n");
            texture_cube_map = true;
        }
    } else {
        max_cube_map_texture_size = 0;
    }
    if (!core_profile && extension_supported("GL_ARB_texture_env_add")) {
        log_message("TexEnv add installed!\n");
        texture_env_add = true;
    }
    if (gl_version > 0x101 || extension_supported("GL_EXT_texture_edge_clamp") ||
        extension_supported("GL_SGI_texture_edge_clamp")) {
        texture_edge_clamp = true;
    } else {
        texture_edge_clamp = extension_supported("GL_SGIS_texture_edge_clamp");
    }
    if (extension_supported("GL_ARB_texture_non_power_of_two")) {
        texture_non_power_of_two = true;
    }
    if (extension_supported("GL_ARB_texture_rectangle") || extension_supported("GL_EXT_texture_rectangle")) {
        texture_rectangle = true;
    }
    if (!core_profile) {
        texture_env_combine = extension_supported("GL_EXT_texture_env_combine");
        texture_env_combine_arb = extension_supported("GL_ARB_texture_env_combine");
        texture_env_dot3 = extension_supported("GL_EXT_texture_env_dot3");
        texture_env_dot3_arb = extension_supported("GL_ARB_texture_env_dot3");
    }
    generate_mipmap = extension_supported("GL_SGIS_generate_mipmap");
    depth_texture = extension_supported("GL_ARB_depth_texture");
    if (depth_texture) {
        log_message("GL_ARB_depth_texture installed!\n");
    }
    shadow = extension_supported("GL_ARB_shadow");
    if (depth_texture) {
        log_message("GL_ARB_shadow installed!\n");
    }
    if (!core_profile) {
        fragment_program_shadow = extension_supported("GL_ARB_fragment_program_shadow");
        if (fragment_program_shadow) {
            log_message("GL_ARB_fragment_program_shadow installed!\n");
        }
        texture_shader = extension_supported("GL_NV_texture_shader");
        if (texture_shader) {
            log_message("GL_NV_texture_shader installed\n");
            texture_shader_2 = extension_supported("GL_NV_texture_shader2");
            if (texture_shader_2) {
                log_message("GL_NV_texture_shader2 installed\n");
                texture_shader_3 = extension_supported("GL_NV_texture_shader3");
                if (texture_shader_3) {
                    log_message("GL_NV_texture_shader3 installed\n");
                }
            }
        }
    }
    if (extension_supported("GL_ARB_depth_buffer_float")) {
        log_message("Floating point depth buffer installed!\n");
        depth_buffer_float = true;
    }
    if (extension_supported("GL_EXT_packed_depth_stencil")) {
        log_message("GL_EXT_packed_depth_stencil installed!\n");
        packed_depth_stencil = true;
    }
    if (core_profile || extension_supported("GL_ARB_pixel_buffer_object")) {
        log_message("GL_ARB_pixel_buffer_object installed!\n");
        pixel_buffer_object = true;
    }
    if (!core_profile) {
        return;
    }
    log_integer(GLParameter::max_samples, "GL_MAX_SAMPLES: %d\n");
    log_integer(GLParameter::max_color_texture_samples, "GL_MAX_COLOR_TEXTURE_SAMPLES: %d\n");
    log_integer(GLParameter::max_depth_texture_samples, "GL_MAX_DEPTH_TEXTURE_SAMPLES: %d\n");
}

void OpenGLCapabilities::initialize_draw_elements() {
    log_message("GL 1.2 glDrawRangeElements installed.\n");
    max_elements_vertices = 0;
    draw_range_elements = true;
    if (get_integer(GLParameter::max_elements_vertices, &max_elements_vertices) <= 0) {
        max_elements_vertices = INT32_MAX;
    }
    log_at_level(LogLevel::system)("GL_MAX_ELEMENTS_VERTICES_EXT: %d\n", max_elements_vertices);
    max_elements_indices = 0;
    if (get_integer(GLParameter::max_elements_indices, &max_elements_indices) <= 0) {
        max_elements_indices = INT32_MAX;
    }
    log_at_level(LogLevel::system)("GL_MAX_ELEMENTS_INDICES_EXT: %d\n", max_elements_indices);
}

void OpenGLCapabilities::initialize_texture_storage() {
    if (gl_version > 0x401) {
        log_message("GL 4.2 texture_storage installed.\n");
    } else if (extension_supported("GL_ARB_texture_storage")) {
        log_message("GL_ARB_texture_storage installed.\n");
    } else {
        return;
    }
    texture_storage = true;
}

void OpenGLCapabilities::initialize_debug_output() {
    debug_output = gl_version >= 0x403;
}

void OpenGLCapabilities::initialize_buffer_objects() {
    if (!core_profile) {
        return;
    }
    vertex_buffer_object = true;
    map_buffer_range = true;
    log_message("map buffer range installed!\n");
}

void OpenGLCapabilities::initialize_vertex_array_objects() {
    if (!core_profile) {
        return;
    }
    vertex_array_object = true;
}

void OpenGLCapabilities::initialize_uniform_buffer_objects() {
    if (!core_profile || gl_version < 0x302) {
        return;
    }
    log_message("Uniform buffer object installed.\n");
    log_integer(GLParameter::max_uniform_buffer_bindings, "GL_MAX_UNIFORM_BUFFER_BINDING: %d\n");
    log_integer(GLParameter::max_uniform_block_size, "GL_MAX_UNIFORM_BLOCK_SIZE: %d\n");
    log_integer(GLParameter::max_vertex_uniform_blocks, "GL_MAX_VERTEX_UNIFORM_BLOCKS: %d\n");
    log_integer(GLParameter::max_fragment_uniform_blocks, "GL_MAX_FRAGMENT_UNIFORM_BLOCKS: %d\n");
}

void OpenGLCapabilities::initialize_framebuffer_objects() {
    framebuffer_object = false;
    framebuffer_blit = false;
    framebuffer_multisample = false;
    if (!core_profile || gl_version < 0x300) {
        return;
    }
    framebuffer_object = true;
    GLint attachments = 0;
    glGetIntegerv(static_cast<GLenum>(GLParameter::max_color_attachments), &attachments);
    log_at_level(LogLevel::system)("GL_MAX_COLOR_ATTACHMENTS: %d\n", attachments);
    max_color_attachments = attachments;
    framebuffer_blit = true;
    framebuffer_multisample = true;
}

void OpenGLCapabilities::initialize_sampler_objects() {
    sampler_objects = false;
    if (!core_profile) {
        return;
    }
    sampler_objects = true;
    log_message("Sampler objects installed.\n");
}

bool OpenGLCapabilities::validate_shader_resource_limits() {
    auto valid = true;
    if (shader_object_support.vertex_shader) {
        GLint attributes = 0;
        GLint uniform_components = 0;
        GLint varying_floats = 0;
        GLint combined_units = 0;
        GLint vertex_units = 0;
        GLint texture_units = 0;
        GLint coordinates = 0;
        glGetError();
        get_integer(GLParameter::max_vertex_attributes, &attributes);
        get_integer(GLParameter::max_vertex_uniform_components, &uniform_components);
        get_integer(GLParameter::max_varying_floats, &varying_floats);
        get_integer(GLParameter::max_combined_texture_image_units, &combined_units);
        get_integer(GLParameter::max_vertex_texture_image_units, &vertex_units);
        get_integer(GLParameter::max_texture_image_units, &texture_units);
        get_integer(GLParameter::max_texture_coordinates, &coordinates);
        valid = glGetError() != GL_INVALID_ENUM && attributes >= 0x10 && uniform_components >= 0x200 && varying_floats >= 0x20 &&
                combined_units >= 2 && vertex_units >= 0 && texture_units >= 2 && coordinates >= 2;
        if (!valid) {
            log_message("GL_ARB_vertex_shader resource limits are not valid!\n");
        }
    }
    if (!shader_object_support.fragment_shader) {
        return valid;
    }
    GLint uniform_components = 0;
    GLint texture_units = 0;
    GLint coordinates = 0;
    glGetError();
    get_integer(GLParameter::max_fragment_uniform_components, &uniform_components);
    get_integer(GLParameter::max_texture_image_units, &texture_units);
    get_integer(GLParameter::max_texture_coordinates, &coordinates);
    if (glGetError() != GL_INVALID_ENUM && uniform_components >= 0x40 && texture_units >= 2 && coordinates > 1) {
        return valid;
    }
    log_message("GL_ARB_fragment_shader resource limits are not valid!\n");
    return false;
}

void OpenGLCapabilities::initialize_occlusion_queries() {
    occlusion_query = false;
    if (!core_profile) {
        return;
    }
    log_message("Occlusion query installing...");
    GLint bits = 0;
    glGetQueryiv(GL_SAMPLES_PASSED, GL_QUERY_COUNTER_BITS, &bits);
    if (bits <= 0) {
        log_at_level(LogLevel::notice)("failed because of too restrictive resource limits!\n");
        return;
    }
    log_message("installed.\n");
    log_at_level(LogLevel::system)("  GL_QUERY_COUNTER_BITS_ARB: %d\n", bits);
    occlusion_query = true;
}

void OpenGLCapabilities::initialize_fences() {
    apple_fence = false;
    sync_objects = false;
    if (!core_profile || gl_version < 0x302) {
        return;
    }
    log_message("GL 3.2 Sync installed.\n");
    sync_objects = true;
}

void OpenGLCapabilities::measure_read_pixels_formats(BackBufferSize const* size) {
    JobState const job_state;
    if (!bgra) {
        return;
    }
    read_pixels_reserved_preference = false;
    read_pixels_bgra_preferred = false;
    if (size->width < 1 || size->height < 1) {
        return;
    }
    auto const type = gl_version > 0x101 ? GL_UNSIGNED_INT_8_8_8_8_REV : GL_UNSIGNED_BYTE;
    auto const width = size->width < READ_PIXELS_EXTENT_LIMIT ? size->width : READ_PIXELS_EXTENT_LIMIT;
    auto const height = size->height < READ_PIXELS_EXTENT_LIMIT ? size->height : READ_PIXELS_EXTENT_LIMIT;
    auto* const pixels = allocate_aligned_memory(static_cast<std::uint32_t>(width * height) * 4);
    glPixelStorei(static_cast<GLenum>(GLParameter::pack_alignment), 4);
    read_buffer(GL_BACK);
    auto const read = [&](GLenum format) { read_pixels(0, 0, width, height, format, type, pixels); };
    for (std::int32_t pair = 0; pair < 5; ++pair) {
        read(0x80e1);
        read(0x1908);
    }
    auto const bgra_start = System::profiling_clock_nanoseconds();
    for (std::int32_t index = 0; index < READ_PIXELS_MEASURED_READS; ++index) {
        read(0x80e1);
    }
    auto const bgra_end = System::profiling_clock_nanoseconds();
    auto const rgba_start = System::profiling_clock_nanoseconds();
    auto const bgra_duration = bgra_end - bgra_start;
    for (std::int32_t index = 0; index < READ_PIXELS_MEASURED_READS; ++index) {
        read(0x1908);
    }
    auto const rgba_end = System::profiling_clock_nanoseconds();
    log_at_level(LogLevel::system)("ReadPixels: GL_BGRA_EXT: %" PRIu64 "us\n", System::nanoseconds_to_microseconds(bgra_duration));
    auto const rgba_duration = rgba_end - rgba_start;
    log_at_level(LogLevel::system)("ReadPixels: GL_RGBA: %" PRIu64 "us\n", System::nanoseconds_to_microseconds(rgba_duration));
    read_pixels_bgra_preferred = bgra_duration < rgba_duration;
    if (bgra_duration < rgba_duration) {
        log_message("ReadPixels: GL_BGRA_EXT is preferred.\n");
    }
    if (pixels != nullptr) {
        free_aligned_memory(pixels);
    }
}

void OpenGLCapabilities::detect_shading_language_version() {
    if (!core_profile && !shader_object_support.shader_objects) {
        return;
    }
    glGetError();
    auto const* text = reinterpret_cast<char const*>(glGetString(GL_SHADING_LANGUAGE_VERSION));
    std::uint16_t version = 0x100;
    if (text != nullptr) {
        log_at_level(LogLevel::system)("GL_SHADING_LANGUAGE_VERSION: %s\n", text);
        version = parse_version(text);
    } else {
        ASSERT(glGetError() == GL_INVALID_ENUM);
    }
    shading_language_version = version;
    log_at_level(LogLevel::system)("Detected shading language version: %d.%d\n", version >> 8, version & 0xff);
}

bool OpenGLCapabilities::initialize(BackBufferSize const* size) {
    initialize_defaults();
    detect_vendor();
    gl_version = parse_version(version);
    if (core_profile && gl_version < MINIMUM_CORE_VERSION) {
        log_at_level(LogLevel::error)("Requires OpenGL 3.3 or newer\n");
        return false;
    }
    max_color_attachments = 0;
    GLint anisotropy = 0;
    glGetError();
    glGetIntegerv(static_cast<GLenum>(GLParameter::max_texture_size), &max_texture_size);
    if (glGetError() == GL_INVALID_ENUM) {
        max_texture_size = FALLBACK_MAX_TEXTURE_SIZE;
    }
    max_texture_lod_bias = 0;
    glGetFloatv(static_cast<GLenum>(GLParameter::max_texture_lod_bias), &max_texture_lod_bias);
    max_array_texture_layers = 0;
    max_3d_texture_size = 0;
    max_varying_vectors = 0;
    log_extensions();
    if (core_profile) {
        query_core_limits();
    }
    initialize_texture_compression();
    initialize_texture_features();
    initialize_draw_elements();
    initialize_texture_storage();
    initialize_debug_output();
    initialize_buffer_storage();
    initialize_buffer_objects();
    initialize_vertex_array_objects();
    initialize_uniform_buffer_objects();
    initialize_framebuffer_objects();
    initialize_sampler_objects();
    initialize_separate_shader_objects();
    if (!validate_shader_resource_limits()) {
        shader_object_support = {};
    }
    initialize_occlusion_queries();
    initialize_fences();
    measure_read_pixels_formats(size);
    query_texture_unit_limits();
    if (extension_supported("GL_EXT_texture_filter_anisotropic")) {
        glGetIntegerv(static_cast<GLenum>(GLParameter::max_texture_max_anisotropy), &anisotropy);
    } else {
        anisotropy = 0;
    }
    max_texture_max_anisotropy = anisotropy;
    detect_shading_language_version();
    return true;
}

namespace {
constexpr std::array<char const*, 4> VENDOR_MESSAGES = {
    "AMD graphics detected",
    "NVIDIA graphics detected",
    "Intel graphics detected",
    "Apple Metal graphics detected",
};
}

void OpenGLCapabilities::detect_vendor() {
    if (renderer == nullptr) {
        renderer = reinterpret_cast<char const*>(glGetString(GL_RENDERER));
    }
    if (vendor == nullptr) {
        vendor = reinterpret_cast<char const*>(glGetString(GL_VENDOR));
    }
    if (version == nullptr) {
        version = reinterpret_cast<char const*>(glGetString(GL_VERSION));
    }
    if (starts_with(vendor, "AMD") || starts_with(vendor, "ATI")) {
        vendor_id = Vendor::amd;
        return;
    }
    if (starts_with(vendor, "NVIDIA") || starts_with(renderer, "NVIDIA ")) {
        vendor_id = Vendor::nvidia;
        return;
    }
    if (starts_with(vendor, "Intel") || starts_with(renderer, "Intel ")) {
        vendor_id = Vendor::intel;
        return;
    }
    if (starts_with(vendor, "Apple") && starts_with(version, "4.1 Metal ")) {
        vendor_id = Vendor::apple;
        return;
    }
    vendor_id = Vendor::unknown;
    if (starts_with(vendor, "Apple")) {
        vendor_id = Vendor::apple;
    }
}

void OpenGLCapabilities::log_driver_strings() {
    detect_vendor();
    log_at_level(LogLevel::system)("GL_VENDOR: %s\n", vendor);
    log_at_level(LogLevel::system)("GL_RENDERER: %s\n", renderer);
    log_at_level(LogLevel::system)("GL_VERSION: %s\n", version);
    auto const index = static_cast<std::uint32_t>(vendor_id) - 1;
    if (index > 3) {
        return;
    }
    leveled_log()(LogLevel::system, "%s\n", VENDOR_MESSAGES[index]);
}

bool OpenGLCapabilities::extension_supported(char const* name) const {
    if (core_profile) {
        GLint count = 0;
        glGetIntegerv(GL_NUM_EXTENSIONS, &count);
        if (count < 1) {
            return false;
        }
        for (GLuint index = 0;; ++index) {
            auto const extension = reinterpret_cast<char const*>(glGetStringi(GL_EXTENSIONS, index));
            if (std::strcmp(name, extension) == 0) {
                return true;
            }
            if (static_cast<GLint>(index + 1) >= count) {
                return false;
            }
        }
    }
    auto const* cursor = reinterpret_cast<char const*>(glGetString(GL_EXTENSIONS));
    if (cursor == nullptr) {
        return false;
    }
    auto const length = static_cast<std::ptrdiff_t>(std::strlen(cursor));
    if (length < 1) {
        return false;
    }
    auto const* const end = cursor + length;
    auto const name_length = std::strlen(name);
    while (true) {
        auto const token_length = std::strcspn(cursor, " ");
        if (name_length == token_length && std::strncmp(name, cursor, name_length) == 0) {
            return true;
        }
        cursor = cursor + token_length + 1;
        if (cursor >= end) {
            return false;
        }
    }
}
}
