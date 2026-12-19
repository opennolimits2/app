#include "engine/opengl/opengl_texture.hpp"

#include "engine/allege.hpp"
#include "engine/engine_option.hpp"
#include "engine/log_function.hpp"
#include "engine/opengl/gl_shared_sampler.hpp"
#include "engine/opengl/gl_texture.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl_resources.hpp"
#include "engine/opengl/opengl_tools.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/texture_creation.hpp"
#include "engine/texture_image.hpp"
#include "engine/texture_image_levels.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
namespace {
constexpr GLenum GENERATE_MIPMAP_PARAMETER = 0x8191;
}

bool Renderer::validate_texture_parameters(std::int32_t side_count, TextureImageLevels const* sides, TextureFlag const* flags,
                                           std::uint8_t msaa) const {
    auto const requested_flags = *flags;
    auto const cube = has_flag(requested_flags, TextureFlag::cube_map);
    auto const array = has_flag(requested_flags, TextureFlag::array);
    if (cube && array) {
        return rejected("createTexture: cubemap and array used at the same time\n");
    }
    if (cube) {
        if (side_count != CUBE_SIDE_COUNT) {
            return rejected("createTexture: invalid number of images\n");
        }
    } else if (array) {
        if (side_count < 1) {
            return rejected("createTexture: invalid number of images\n");
        }
        std::int32_t maximum_layers = 0;
        get_integer(RendererInteger::maximum_array_layers, &maximum_layers);
        if (side_count > maximum_layers) {
            return rejected("createTexture: invalid number of images\n");
        }
    } else if (side_count != 1) {
        return rejected("createTexture: invalid number of images\n");
    }
    auto const level_count = sides->count;
    if (level_count == 0) {
        return rejected("createTexture: no images\n");
    }
    auto const format = sides->level_format(0);
    if (format == PixelFormat::none) {
        return rejected("createTexture: invalid pixel format\n");
    }
    auto const size = sides->level_size(0);
    if (size.width < 1 || size.height < 1) {
        return rejected("createTexture: zero size\n");
    }
    for (std::int32_t level = 0; level != level_count; ++level) {
        if (sides->levels[static_cast<std::size_t>(level)]->format != format) {
            return rejected("createTexture: mipmaps have different format\n");
        }
    }
    auto const depth = is_depth_format(format);
    if (cube && depth) {
        return rejected("createTexture: depth texture cannot be cubemap\n");
    }
    if (array && depth) {
        return rejected("createTexture: depth texture cannot be array\n");
    }
    auto const current_flags = *flags;
    auto const multisample = is_multisample(msaa);
    if (has_flag(current_flags, TextureFlag::depth_compare) && !depth) {
        return rejected("createTexture: Depth shadow flags must be set for depth texture format only\n");
    }
    if (depth) {
        if (level_count != 1) {
            return rejected("createTexture: Depth texture must not have mipmaps\n");
        }
        if (multisample) {
            return rejected("createTexture: Depth texture must not be MSAA\n");
        }
        if (sides->levels[0]->data_size != 0) {
            return rejected("createTexture: Depth texture must not have init data\n");
        }
        if (has_flag(current_flags, TextureFlag::mipmaps | texture_filter_flags | TextureFlag::automatic_mipmaps)) {
            return rejected("createTexture: Depth texture format has mipmap flags\n");
        }
    } else if (multisample) {
        if (level_count != 1) {
            return rejected("createTexture: Multisample texture must not have mipmaps\n");
        }
        if (sides->levels[0]->data_size != 0) {
            return rejected("createTexture: Multisample texture must not have init data\n");
        }
        if (cube || array) {
            return rejected("createTexture: Multisample texture not supported for cubemap or array\n");
        }
        return true;
    }
    if (cube && size.width != size.height) {
        return rejected("createTexture: cube texture must be square\n");
    }
    if (!cube && !array) {
        return true;
    }
    for (std::int32_t side = 1; side < side_count; ++side) {
        auto const& levels = sides[side];
        if (levels.count != level_count || levels.level_format(0) != format) {
            return rejected("createTexture: some images have different dimension or mipmap counts or formats\n");
        }
        auto const side_size = levels.level_size(0);
        if (side_size.width != size.width || side_size.height != size.height) {
            return rejected("createTexture: some images have different dimension or mipmap counts or formats\n");
        }
    }
    return true;
}
}

namespace engine::opengl {
namespace {
constexpr std::size_t TEXTURE_NAME_POOL_SIZE = 0x100;

constexpr GLenum MAXIMUM_ANISOTROPY = 0x84fe;
constexpr GLenum LEGACY_RGB_FORMAT = 3;
constexpr GLenum LEGACY_RGBA_FORMAT = 4;
constexpr GLenum COMPRESSED_RGBA_S3TC_DXT1 = 0x83f1;
constexpr GLenum COMPRESSED_RGBA_S3TC_DXT3 = 0x83f2;
constexpr GLenum COMPRESSED_RGBA_S3TC_DXT5 = 0x83f3;
constexpr GLenum COMPRESSED_SRGB_S3TC_DXT1 = 0x8c4c;
constexpr GLenum COMPRESSED_SRGB_ALPHA_S3TC_DXT1 = 0x8c4d;
constexpr GLenum COMPRESSED_SRGB_ALPHA_S3TC_DXT3 = 0x8c4e;
constexpr GLenum COMPRESSED_SRGB_ALPHA_S3TC_DXT5 = 0x8c4f;

bool checked_gl_error(char const* context) {
    return RendererStaticFlags::instance().opengl_texture_error_checking && check_gl_error(context);
}

}

namespace {

bool has_data(TextureImage const* image) {
    return image->referenced_data != nullptr || !image->storage.empty();
}

}

namespace {

bool upload_without_data(GLenum target, GLint level, GLenum internal_format, TextureImage const* image, GLenum layout, GLenum type) {
    glTexImage2D(target, level, static_cast<GLint>(internal_format), image->size.width, image->size.height, 0, layout, type, nullptr);
    return checked_gl_error("glTexImage2D");
}

bool upload_with_data(GLenum target, GLint level, GLenum internal_format, TextureImage const* image, GLint row_length, GLenum layout,
                      GLenum type) {
    if (unpack_row_length_cache != row_length) {
        unpack_row_length_cache = row_length;
        glPixelStorei(GL_UNPACK_ROW_LENGTH, row_length);
    }
    glTexImage2D(target, level, static_cast<GLint>(internal_format), image->size.width, image->size.height, 0, layout, type,
                 image->data());
    return checked_gl_error("glTexImage2D");
}

bool upload_float(GLenum target, GLint level, GLenum internal_format, TextureImage const* image, GLenum layout,
                  std::uint64_t bytes_per_pixel) {
    if (!has_data(image)) {
        return upload_without_data(target, level, internal_format, image, layout, GL_FLOAT);
    }
    auto const pitch = static_cast<std::uint64_t>(static_cast<std::int64_t>(image->pitch));
    auto const row_bytes = bytes_per_pixel * static_cast<std::uint64_t>(static_cast<std::int64_t>(image->size.width));
    auto const row_length = row_bytes == pitch ? 0 : static_cast<GLint>(pitch / bytes_per_pixel);
    return upload_with_data(target, level, internal_format, image, row_length, layout, GL_FLOAT);
}

}

namespace {

void set_sampler_filters(GLuint sampler, GLint magnification, GLint minification) {
    glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, magnification);
    glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, minification);
}

}

bool OpenGLRenderer::upload_level(GLenum target, GLint level, GLenum internal_format, TextureImage const* image) const {
    auto const format = image->format;
    auto const width = image->size.width;
    auto const pitch = image->pitch;
    switch (format) {
    case PixelFormat::dxt1:
    case PixelFormat::dxt3:
    case PixelFormat::dxt5:
    case PixelFormat::bc4:
    case PixelFormat::bc5:
        if (!has_data(image)) {
            report_image_format("createTexture: unexpected missing for image format: ", format);
        }
        glCompressedTexImage2D(target, level, internal_format, width, image->size.height, 0, static_cast<GLsizei>(image->data_size),
                               image->data());
        return checked_gl_error("glCompressedTexImage2D");
    case PixelFormat::none:
    case PixelFormat::rgb10a2:
    case PixelFormat::rg16_float:
    case PixelFormat::rgba16_float:
        if (has_data(image)) {
            report_image_format("createTexture: unexpected data for image format: ", format);
        }
        return upload_without_data(target, level, internal_format, image, GL_RGBA, GL_UNSIGNED_BYTE);
    case PixelFormat::rgbx8:
    case PixelFormat::rgba8:
    case PixelFormat::bgra8: {
        if (RendererStaticFlags::instance().opengl_texture_error_checking) {
            check_gl_error(nullptr);
        }
        if (!has_data(image)) {
            return upload_without_data(target, level, internal_format, image, GL_RGBA, GL_UNSIGNED_BYTE);
        }
        auto const layout = format == PixelFormat::bgra8 ? GL_BGRA : GL_RGBA;
        return upload_with_data(target, level, internal_format, image, pitch == width * 4 ? 0 : pitch / 4, layout, GL_UNSIGNED_BYTE);
    }
    case PixelFormat::r32_float:
        return upload_float(target, level, internal_format, image, GL_RED, 4);
    case PixelFormat::rg32_float:
        return upload_float(target, level, internal_format, image, GL_RG, 8);
    case PixelFormat::rgba32_float:
        return upload_float(target, level, internal_format, image, GL_RGBA, 16);
    case PixelFormat::r16:
        if (!has_data(image)) {
            return upload_without_data(target, level, internal_format, image, GL_RED, GL_UNSIGNED_SHORT);
        }
        return upload_with_data(target, level, internal_format, image, pitch == width * 2 ? 0 : pitch / 2, GL_RED, GL_UNSIGNED_SHORT);
    case PixelFormat::r8:
        require_modern_profile("createTexture: R8 format only available on modernGL renderer");
        if (!has_data(image)) {
            return upload_without_data(target, level, internal_format, image, GL_RED, GL_UNSIGNED_BYTE);
        }
        return upload_with_data(target, level, internal_format, image, pitch == width ? 0 : pitch, GL_RED, GL_UNSIGNED_BYTE);
    case PixelFormat::rg8:
        require_modern_profile("createTexture: RG8 format only available on modernGL renderer");
        if (!has_data(image)) {
            return upload_without_data(target, level, internal_format, image, GL_RG, GL_UNSIGNED_BYTE);
        }
        return upload_with_data(target, level, internal_format, image, pitch == width * 2 ? 0 : pitch / 2, GL_RG, GL_UNSIGNED_BYTE);
    case PixelFormat::depth16:
    case PixelFormat::depth24:
    case PixelFormat::depth32_float:
    case PixelFormat::depth24_stencil8:
        upload_depth(target, internal_format, image);
        return false;
    default:
        report_image_format("createTexture: unknown image format: ", format);
    }
}

bool OpenGLRenderer::upload_array_level(GLint level, GLenum internal_format, TextureImage const* image, std::int32_t layer,
                                        std::int32_t layer_count) const {
    auto const format = image->format;
    auto const width = image->size.width;
    auto const height = image->size.height;
    switch (format) {
    case PixelFormat::dxt1:
    case PixelFormat::dxt3:
    case PixelFormat::dxt5:
    case PixelFormat::bc4:
    case PixelFormat::bc5: {
        if (!has_data(image)) {
            report_image_format("createTexture: unexpected missing for image format: ", format);
        }
        auto const data_size = static_cast<GLsizei>(image->data_size);
        if (layer == 0) {
            glCompressedTexImage3D(GL_TEXTURE_2D_ARRAY, level, internal_format, width, height, layer_count, 0, data_size * layer_count, nullptr);
            if (checked_gl_error("glCompressedTexImage3D")) {
                return true;
            }
        }
        glCompressedTexSubImage3D(GL_TEXTURE_2D_ARRAY, level, 0, 0, layer, width, height, 1, internal_format, data_size, image->data());
        return checked_gl_error("glCompressedTexSubImage3D");
    }
    default:
        break;
    }
    GLenum layout = GL_RGBA;
    GLenum type = GL_UNSIGNED_BYTE;
    auto bytes_per_pixel = 4;
    switch (format) {
    case PixelFormat::rgbx8:
    case PixelFormat::rgba8:
        break;
    case PixelFormat::bgra8:
        layout = GL_BGRA;
        break;
    case PixelFormat::r8:
        layout = GL_RED;
        bytes_per_pixel = 1;
        break;
    case PixelFormat::rg8:
        layout = GL_RG;
        bytes_per_pixel = 2;
        break;
    case PixelFormat::r16:
        layout = GL_RED;
        type = GL_UNSIGNED_SHORT;
        bytes_per_pixel = 2;
        break;
    case PixelFormat::r32_float:
        layout = GL_RED;
        type = GL_FLOAT;
        break;
    case PixelFormat::rg32_float:
        layout = GL_RG;
        type = GL_FLOAT;
        bytes_per_pixel = 8;
        break;
    case PixelFormat::rgba32_float:
        type = GL_FLOAT;
        bytes_per_pixel = 16;
        break;
    default:
        report_image_format("createTexture: unknown image format: ", format);
    }
    if (layer == 0) {
        glTexImage3D(GL_TEXTURE_2D_ARRAY, level, static_cast<GLint>(internal_format), width, height, layer_count, 0, layout, type, nullptr);
        if (checked_gl_error("glTexImage3D")) {
            return true;
        }
    }
    if (!has_data(image)) {
        return false;
    }
    auto const row_length = image->pitch == width * bytes_per_pixel ? 0 : image->pitch / bytes_per_pixel;
    if (unpack_row_length_cache != row_length) {
        unpack_row_length_cache = row_length;
        glPixelStorei(GL_UNPACK_ROW_LENGTH, row_length);
    }
    glTexSubImage3D(GL_TEXTURE_2D_ARRAY, level, 0, 0, layer, width, height, 1, layout, type, image->data());
    return checked_gl_error("glTexSubImage3D");
}

bool OpenGLRenderer::swaps_red_and_blue(GLenum internal_format) const {
    auto const preference = capabilities.read_pixels_reserved_preference;
    switch (internal_format) {
    case GL_BGRA:
        return true;
    case LEGACY_RGB_FORMAT:
    case LEGACY_RGBA_FORMAT:
    case GL_RGB:
    case GL_RGBA:
    case GL_RGB8:
    case GL_RGBA8:
    case GL_SRGB:
    case GL_SRGB8:
    case GL_SRGB_ALPHA:
    case GL_SRGB8_ALPHA8:
        return preference;
    default:
        return false;
    }
}

std::shared_ptr<GLSharedSampler> obtain_shared_sampler(TextureParameterMode mode, bool clamp_s, bool clamp_t, bool clamp_r, TextureFilter filter,
                                                       bool global_filtering) {
    auto const parameter_mode = mode == TextureParameterMode::cube_map ? TextureParameterMode::plain : mode;
    auto& samplers = shared_samplers();
    for (auto const& weak : samplers) {
        auto candidate = weak.lock();
        if (candidate != nullptr && candidate->global_filtering == global_filtering && parameter_mode == candidate->parameter_mode &&
            candidate->filter_level == filter && candidate->clamp_s == clamp_s && candidate->clamp_t == clamp_t && candidate->clamp_r == clamp_r) {
            return candidate;
        }
    }
    GLuint name = 0;
    glGenSamplers(1, &name);
    auto const depth_filter = filter != TextureFilter::point ? GL_LINEAR : GL_NEAREST;
    if (parameter_mode == TextureParameterMode::depth || parameter_mode == TextureParameterMode::depth_compare) {
        set_sampler_filters(name, depth_filter, depth_filter);
        glSamplerParameteri(name, GL_TEXTURE_WRAP_S, clamp_s ? GL_CLAMP_TO_EDGE : GL_REPEAT);
        glSamplerParameteri(name, GL_TEXTURE_WRAP_T, clamp_t ? GL_CLAMP_TO_EDGE : GL_REPEAT);
        if (parameter_mode == TextureParameterMode::depth_compare) {
            glSamplerParameteri(name, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
            glSamplerParameteri(name, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
        }
    } else {
        glSamplerParameteri(name, GL_TEXTURE_WRAP_S, clamp_s ? GL_CLAMP_TO_EDGE : GL_REPEAT);
        glSamplerParameteri(name, GL_TEXTURE_WRAP_T, clamp_t ? GL_CLAMP_TO_EDGE : GL_REPEAT);
        glSamplerParameteri(name, GL_TEXTURE_WRAP_R, clamp_r ? GL_CLAMP_TO_EDGE : GL_REPEAT);
        if (filter == TextureFilter::point) {
            set_sampler_filters(name, GL_NEAREST, GL_NEAREST);
        } else if (filter == TextureFilter::linear) {
            set_sampler_filters(name, GL_LINEAR, GL_LINEAR);
        } else if (filter == TextureFilter::bilinear) {
            set_sampler_filters(name, GL_LINEAR, GL_LINEAR_MIPMAP_NEAREST);
        } else if (filter == TextureFilter::trilinear) {
            set_sampler_filters(name, GL_LINEAR, GL_LINEAR_MIPMAP_LINEAR);
        } else {
            ASSERT(filter > TextureFilter::trilinear);
            set_sampler_filters(name, GL_LINEAR, GL_LINEAR_MIPMAP_LINEAR);
            glSamplerParameteri(name, MAXIMUM_ANISOTROPY, static_cast<GLint>(filter));
        }
    }
    auto result = std::make_shared<GLSharedSampler>(name, parameter_mode, filter, clamp_s, clamp_t, clamp_r, global_filtering);
    samplers.emplace_back(result);
    return result;
}

GLenum OpenGLRenderer::texture_internal_format(PixelFormat format, TextureFlag const* flags) const {
    auto const s3tc = capabilities.s3tc_texture_compression;
    auto const rgtc = s3tc && capabilities.core_profile;
    auto const modern = modern_profile;
    auto const sized = capabilities.gl_version > 0x100;
    auto const srgb = has_flag(*flags, TextureFlag::srgb);
    switch (format) {
    case PixelFormat::r8:
        return modern ? GL_R8 : 0;
    case PixelFormat::rg8:
        return modern ? GL_RG8 : 0;
    case PixelFormat::r16:
        return modern ? GL_R16 : 0;
    case PixelFormat::rgbx8:
        if (!sized) {
            return LEGACY_RGB_FORMAT;
        }
        return srgb ? GL_SRGB8 : GL_RGB8;
    case PixelFormat::rgba8:
    case PixelFormat::bgra8:
        if (!sized) {
            return LEGACY_RGBA_FORMAT;
        }
        return srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8;
    case PixelFormat::rgb10a2:
        return GL_RGB10_A2;
    case PixelFormat::rg16_float:
        return GL_RG16F;
    case PixelFormat::rgba16_float:
        return GL_RGBA16F;
    case PixelFormat::r32_float:
        return GL_R32F;
    case PixelFormat::rg32_float:
        return GL_RG32F;
    case PixelFormat::rgba32_float:
        return GL_RGBA32F;
    case PixelFormat::depth16:
        return GL_DEPTH_COMPONENT16;
    case PixelFormat::depth24:
        return GL_DEPTH_COMPONENT24;
    case PixelFormat::depth32_float:
        return (modern || capabilities.depth_buffer_float) ? GL_DEPTH_COMPONENT32F : 0;
    case PixelFormat::depth24_stencil8:
        return (modern || capabilities.packed_depth_stencil) ? GL_DEPTH24_STENCIL8 : 0;
    case PixelFormat::dxt1:
    case PixelFormat::dxt1a:
        if (!s3tc) {
            return 0;
        }
        return srgb ? COMPRESSED_SRGB_ALPHA_S3TC_DXT1 : COMPRESSED_RGBA_S3TC_DXT1;
    case PixelFormat::dxt3:
        if (!s3tc) {
            return 0;
        }
        return srgb ? COMPRESSED_SRGB_ALPHA_S3TC_DXT3 : COMPRESSED_RGBA_S3TC_DXT3;
    case PixelFormat::dxt5:
        if (!s3tc) {
            return 0;
        }
        return srgb ? COMPRESSED_SRGB_ALPHA_S3TC_DXT5 : COMPRESSED_RGBA_S3TC_DXT5;
    case PixelFormat::bc4:
        return rgtc ? GL_COMPRESSED_RED_RGTC1 : 0;
    case PixelFormat::bc5:
        return rgtc ? GL_COMPRESSED_RG_RGTC2 : 0;
    default:
        return 0;
    }
}

std::shared_ptr<Texture> OpenGLRenderer::create_texture(std::int32_t side_count, TextureImageLevels const* sides, TextureFlag* flags,
                                                        std::uint8_t msaa) {
    std::shared_ptr<GLTexture> texture;
    auto const validation_flags = *flags;
    if (!validate_texture_parameters(side_count, sides, &validation_flags, msaa)) {
        return texture;
    }
    RendererContextLock const context_lock(this);
    auto const depth = is_depth_format(sides->level_format(0));
    if (depth && !modern_profile && !capabilities.depth_texture) {
        log_at_level(LogLevel::error)("createTexture: Depth texture requires extension (ARB_depth_texture), which is not supported!\n");
        return texture;
    }
    std::shared_ptr<GLSharedSampler> sampler;
    std::array<GLuint, 3> names = {};
    auto const current_flags = *flags;
    auto const shadow_compare = (modern_profile || capabilities.shadow) && has_flag(current_flags, TextureFlag::depth_compare);
    auto const generate_mipmap_supported = capabilities.generate_mipmap;
    auto const cube = has_flag(current_flags, TextureFlag::cube_map);
    auto const array = has_flag(current_flags, TextureFlag::array);
    auto target = GL_TEXTURE_2D;
    auto filter_flags = current_flags;
    if (cube) {
        ASSERT(msaa == 0);
        target = GL_TEXTURE_CUBE_MAP;
    } else if (array) {
        ASSERT(msaa == 0);
        target = GL_TEXTURE_2D_ARRAY;
    } else if (is_multisample(msaa)) {
        filter_flags = current_flags | TextureFlag::multisample;
        *flags = filter_flags;
        target = GL_TEXTURE_2D_MULTISAMPLE;
    }
    auto requested_filter = TextureFilter::linear;
    if (has_flag(filter_flags, TextureFlag::point_filter)) {
        requested_filter = TextureFilter::point;
    } else if (!has_flag(filter_flags, TextureFlag::mipmaps) &&
               !(Renderer::instance()->get_boolean(RendererBoolean::automatic_mipmaps) && has_flag(filter_flags, TextureFlag::automatic_mipmaps))) {
        requested_filter = TextureFilter::linear;
    } else if (has_flag(filter_flags, TextureFlag::anisotropic_filter)) {
        std::int32_t anisotropy = 0;
        Renderer::instance()->get_integer(RendererInteger::maximum_anisotropy, &anisotropy);
        requested_filter = anisotropy > 1 ? static_cast<TextureFilter>(anisotropy) : TextureFilter::trilinear;
    } else if (!has_flag(filter_flags, TextureFlag::bilinear_filter | TextureFlag::trilinear_filter)) {
        requested_filter = static_cast<TextureFilter>(texture_anisotropy_value());
    } else {
        requested_filter = has_flag(filter_flags, TextureFlag::trilinear_filter) ? TextureFilter::trilinear : TextureFilter::bilinear;
    }
    auto const automatic_mipmaps_requested = has_flag(current_flags, TextureFlag::automatic_mipmaps) && generate_mipmap_supported;
    auto const mipmapped = sides->count > 1 || automatic_mipmaps_requested;
    auto const filter = mipmapped ? requested_filter : std::min(requested_filter, TextureFilter::linear);
    auto automatic_mipmaps = false;
    if (automatic_mipmaps_requested) {
        if (filter < TextureFilter::bilinear) {
            log_at_level(LogLevel::warning)("createTexture: Automipmap makes no sense because filtering is turned off\n");
        } else {
            automatic_mipmaps = true;
        }
    }
    auto parameter_mode = cube ? TextureParameterMode::cube_map : TextureParameterMode::plain;
    if (depth) {
        parameter_mode = TextureParameterMode::depth_compare;
        if (has_flag(current_flags, TextureFlag::depth_without_compare) || !shadow_compare) {
            *flags = *flags | TextureFlag::depth_without_compare;
            parameter_mode = TextureParameterMode::depth;
        }
    }
    if (is_multisample(msaa)) {
        if (filter != TextureFilter::point || automatic_mipmaps) {
            log_at_level(LogLevel::warning)("createTexture: Multisample texture must have point sampling\n");
            return texture;
        }
    }
    auto const internal_format_flags = *flags;
    auto const internal_format = texture_internal_format(sides->level_format(0), &internal_format_flags);
    if (internal_format == 0) {
        auto const format_name = pixel_format_name(sides->level_format(0));
        log_at_level(LogLevel::error)("createTexture: Internal Error: Invalid pixel format %s\n", format_name.c_str());
        return texture;
    }
    unbind_texture_unit(0);
    auto& active_unit = active_texture_unit();
    if (active_unit != 0) {
        active_unit = 0;
        glActiveTexture(GL_TEXTURE0);
    }
    auto& alignment = unpack_alignment_cache();
    if (alignment != 1) {
        alignment = 1;
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    }
    if (RendererStaticFlags::instance().opengl_texture_error_checking) {
        check_gl_error("before glGenTextures");
    }
    if (msaa == 0) {
        sampler = obtain_shared_sampler(parameter_mode, has_flag(current_flags, TextureFlag::clamp_s), has_flag(current_flags, TextureFlag::clamp_t),
                                        has_flag(current_flags, TextureFlag::clamp_r), filter,
                                        !has_flag(current_flags, texture_filter_flags) && filter >= TextureFilter::bilinear);
    }
    if (free_texture_names.empty()) {
        free_texture_names.resize(TEXTURE_NAME_POOL_SIZE);
        glGenTextures(static_cast<GLsizei>(TEXTURE_NAME_POOL_SIZE), free_texture_names.data());
    }
    names[0] = free_texture_names.front();
    free_texture_names.erase(free_texture_names.begin());
    auto error = checked_gl_error("glGenTextures");
    auto const parameter_layout = parameter_mode == TextureParameterMode::cube_map ? TextureParameterMode::plain : parameter_mode;
    auto const depth_filter = filter != TextureFilter::point ? GL_LINEAR : GL_NEAREST;
    auto const wrap_s_mode = wrap_mode(current_flags, TextureFlag::clamp_s);
    auto const wrap_t_mode = wrap_mode(current_flags, TextureFlag::clamp_t);
    auto const wrap_r_mode = wrap_mode(current_flags, TextureFlag::clamp_r);
    glBindTexture(target, names[0]);
    error = checked_gl_error("glBindTexture") || error;
    if (parameter_layout == TextureParameterMode::depth || parameter_layout == TextureParameterMode::depth_compare) {
        glTexParameteri(target, GL_TEXTURE_MAG_FILTER, depth_filter);
        glTexParameteri(target, GL_TEXTURE_MIN_FILTER, depth_filter);
        glTexParameteri(target, GL_TEXTURE_WRAP_S, wrap_s_mode);
        glTexParameteri(target, GL_TEXTURE_WRAP_T, wrap_t_mode);
        if (parameter_layout == TextureParameterMode::depth_compare) {
            glTexParameteri(target, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
            glTexParameteri(target, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
        }
    } else if (msaa == 0) {
        glTexParameteri(target, GL_TEXTURE_WRAP_S, wrap_s_mode);
        glTexParameteri(target, GL_TEXTURE_WRAP_T, wrap_t_mode);
        glTexParameteri(target, GL_TEXTURE_WRAP_R, wrap_r_mode);
        if (filter >= TextureFilter::anisotropic) {
            glTexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(target, MAXIMUM_ANISOTROPY, static_cast<GLint>(filter));
        } else if (filter == TextureFilter::bilinear) {
            glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST);
            glTexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        } else if (filter == TextureFilter::linear) {
            glTexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        } else if (filter == TextureFilter::trilinear) {
            glTexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        } else {
            glTexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        }
    }
    if (automatic_mipmaps && msaa == 0) {
        glTexParameteri(target, GENERATE_MIPMAP_PARAMETER, 1);
    } else if (is_multisample(msaa)) {
        auto const* const image = sides->levels[0].get();
        std::int32_t samples = msaa;
        get_integer(RendererInteger::multisample_samples, &samples);
        glTexImage2DMultisample(target, samples, internal_format, image->size.width, image->size.height, 1);
        error = checked_gl_error("glTexImage2DMultisample") || error;
    }
    if (!is_multisample(msaa)) {
        for (std::int32_t side = 0; side < side_count; ++side) {
            auto side_target = target;
            if (cube) {
                side_target = GL_TEXTURE_CUBE_MAP_POSITIVE_X + static_cast<GLenum>(side);
            }
            auto const& levels = sides[side];
            auto const level_count = levels.count;
            if (level_count < 1 || error) {
                continue;
            }
            for (std::int32_t level = 0; level < level_count && !error; ++level) {
                auto const* const image = levels.levels[static_cast<std::size_t>(level)].get();
                if (array) {
                    error = upload_array_level(level, internal_format, image, side, side_count) || error;
                } else {
                    error = upload_level(side_target, level, internal_format, image) || error;
                }
            }
        }
    }
    glBindTexture(target, 0);
    auto const failed = checked_gl_error("glBindTexture 0") || error;
    if (failed) {
        for (auto& name : names) {
            if (name != 0) {
                glDeleteTextures(1, &name);
                name = 0;
            }
        }
        return texture;
    }
    auto const swap_red_and_blue = swaps_red_and_blue(internal_format);
    auto const size = sides->level_size(0);
    auto const format = sides->level_format(0);
    auto srgb = false;
    switch (internal_format) {
    case GL_SRGB:
    case GL_SRGB8:
    case GL_SRGB_ALPHA:
    case GL_SRGB8_ALPHA8:
    case GL_COMPRESSED_SRGB:
    case GL_COMPRESSED_SRGB_ALPHA:
    case COMPRESSED_SRGB_S3TC_DXT1:
    case COMPRESSED_SRGB_ALPHA_S3TC_DXT1:
    case COMPRESSED_SRGB_ALPHA_S3TC_DXT3:
    case COMPRESSED_SRGB_ALPHA_S3TC_DXT5:
        srgb = true;
        break;
    default:
        break;
    }
    texture = std::make_shared<GLTexture>(names.data(), 1, target, &size, format, flags, msaa, has_flag(current_flags, TextureFlag::streaming), srgb,
                                          swap_red_and_blue, &sampler);
    names = {};
    return texture;
}
}
