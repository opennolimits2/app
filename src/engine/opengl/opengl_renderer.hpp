#pragma once

#include "engine/application_callback_handler.hpp"
#include "engine/back_buffer_size.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/frame_statistics.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/head_mounted_pose.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/light_group.hpp"
#include "engine/lightweight_semaphore.hpp"
#include "engine/matrix.hpp"
#include "engine/opengl/default_framebuffer.hpp"
#include "engine/opengl/gl_frame_buffer.hpp"
#include "engine/opengl/gl_index_buffer.hpp"
#include "engine/opengl/gl_render_buffer.hpp"
#include "engine/opengl/gl_stream_buffer_base.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/pixel_format.hpp"
#include "engine/read_color_pixels_cache.hpp"
#include "engine/render_buffer.hpp"
#include "engine/render_pass_object.hpp"
#include "engine/render_target_attachment_bit.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/semaphore.hpp"
#include "engine/spin_lock.hpp"
#include "engine/thread.hpp"
#include "engine/vector.hpp"
#include "engine/virtual_reality_device.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct JobState;
struct LightCommand;
struct Material;
struct SunLightCommand;
struct TextureBinding;
struct TextureImage;
struct RenderPass;
struct RenderProgram;
struct RendererShaderSetup;
struct RenderQueue;
struct Shader;
struct ShaderSetupPass;
struct TextureImageLevels;
struct RenderBuffer;
struct SharedResourceClass;
struct UniversalRenderProgram;
struct Texture;
struct VertexBufferBindSetup;

struct RefObject;
struct ShaderDefines;
enum class MatrixStateBit : std::uint16_t;

namespace lowlevelshader {
enum class ProgramParameterBinding : std::int32_t;
}

}

namespace engine::opengl {
enum class RenderStateFlag : std::uint32_t {
    blending = 0x1,
    depth_writes_disabled = 0x2,
    polygon_offset = 0x4,
    culling_disabled = 0x8,
    stencil_test = 0x10,
    alpha_to_coverage = 0x20,
};
}

template <>
inline constexpr bool is_flag_enum<engine::opengl::RenderStateFlag> = true;

namespace engine::opengl {
struct GL3Program;
struct GLOcclusionQuery;
struct GLVertexBuffer;
struct GLIndexBuffer;
struct GLTexture;
struct GLReadColorPixelsCache;

enum class Vendor : std::uint8_t {
    unknown = 0,
    amd = 1,
    nvidia = 2,
    intel = 3,
    apple = 4,
};

enum class OpenGLRendererClass : std::uint8_t {
    none = 0,
    opengl_4_4 = 1,
    opengl_4_1 = 2,
    opengl_4_0 = 3,
    opengl_3_3 = 4,
};

struct ShaderObjectSupport {
    bool shader_objects = false;
    bool shading_language_100 = false;
    bool vertex_shader = false;
    bool fragment_shader = false;
};

struct BlendFunction {
    GLenum source = 0;
    GLenum destination = 0;
};

struct StencilState {
    GLenum function = 0;
    GLint value_mask = 0;
    GLenum fail = 0;
    GLenum depth_fail = 0;
    GLenum depth_pass = 0;
};

enum class StreamBufferMode : std::uint8_t {
    vertex = 0,
    index = 1,
};

GLStreamBufferBase* create_buffer_storage_stream_buffer(StreamBufferMode mode, std::uint32_t capacity, char const* name);
GLStreamBufferBase* create_buffer_data_zero_stream_buffer(StreamBufferMode mode, std::uint32_t capacity);
void log_debug_message(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, char const* message, void const* user);
std::int32_t& unpack_alignment_cache();
inline std::int32_t unpack_row_length_cache = 0;
bool debug_output_requested();
BlendFunction& blend_function_cache();
StencilState& stencil_state();
GLint& stencil_reference();
inline std::unique_ptr<GLStreamBufferBase> index_stream_buffer;
inline std::uint16_t* index_scratch = nullptr;
inline GLuint strip_index_buffer{};
inline std::unique_ptr<GLStreamBufferBase> instance_stream_buffer;
inline GLuint uniform_buffer{};
inline std::array<GLuint, 8> bound_uniform_buffer_bases{};
inline GLuint bound_uniform_buffer{};
void upload_uniform_buffer();


struct TextureUnitBinding {
    GLuint texture = 0;
    GLenum target = 0;
    GLuint sampler = 0;
};

struct GLReadColorPixelsCache : ReadColorPixelsCache {
    std::uint8_t bytes_per_pixel = 0;
    bool buffer_storage = false;
    GLuint pixel_buffer = 0;
    std::uint64_t pixel_buffer_size = 0;
    GLsync fence = nullptr;
    std::uint8_t const* buffer_storage_mapped_ptr = nullptr;

    GLReadColorPixelsCache();
    ~GLReadColorPixelsCache() override;
    bool start_read(RendererContext* context, FrameBuffer* frame_buffer, std::uint32_t attachment, ViewportRectangle const* viewport,
                    PixelFormat format, bool asynchronous) override;
    bool is_read_complete() const override;
    bool finish_read(void const* unused, bool flip_vertically, void* destination) override;
};

inline RenderStateFlag render_state_flags{};
inline std::int32_t color_mask_cache = 0;
GLFrameBuffer*& current_render_target();
inline std::int32_t frame_fence_index = 0;
inline std::array<GLsync, 3> frame_fences{};
inline std::array<GLuint, 3> apple_frame_fences{};
inline std::int32_t apple_frame_fence_index = 0;
std::array<TextureUnitBinding, 16>& texture_units();
GLuint& active_texture_unit();
GLuint& bound_array_buffer();
inline GLuint bound_element_buffer{};
inline GLuint bound_framebuffer{};
std::string& renderer_description();
inline IntrusivePointer<GLFrameBuffer> mirror_texture;
gui::Rect& mirror_viewport();

BackBufferSize render_target_size(GLFrameBuffer const* target);
Vector4<float>& current_light_direction();
Vector4<float>& current_light_color();
void update_light_state_bits();
void apply_light_command(LightCommand const& command);
void apply_sun_light_command(SunLightCommand const& command);
void wait_for_fence(GLsync* fence, bool remove);
void unbind_texture(GLuint texture);
void unbind_texture_unit(GLuint unit);
SharedResourceClass& shader_program_resource_class();

inline void bind_framebuffer_name(GLuint name) {
    if (bound_framebuffer == name) {
        return;
    }
    ++framebuffer_bind_count;
    bound_framebuffer = name;
    bind_framebuffer(GL_FRAMEBUFFER, name);
}
}

namespace engine::opengl {
struct OpenGLCapabilities {
    char const* renderer = nullptr;
    char const* vendor = nullptr;
    char const* version = nullptr;
    std::uint16_t gl_version = 0;
    std::uint16_t shading_language_version = 0;
    bool core_profile = false;
    Vendor vendor_id = Vendor::unknown;
    bool default_on_flag = true;
    bool s3tc_texture_compression = false;
    bool bgra = false;
    bool read_pixels_reserved_preference = false;
    bool read_pixels_bgra_preferred = false;
    bool texture_env_add = false;
    bool draw_range_elements = false;
    bool texture_edge_clamp = false;
    bool texture_non_power_of_two = false;
    bool texture_rectangle = false;
    bool texture_compression = false;
    bool texture_storage = false;
    bool multitexture = false;
    bool separate_specular_color = false;
    bool texture_cube_map = false;
    bool texture_env_combine = false;
    bool texture_env_combine_arb = false;
    bool texture_env_dot3 = false;
    bool texture_env_dot3_arb = false;
    bool vertex_buffer_object = false;
    bool vertex_array_object = false;
    bool map_buffer_range = false;
    bool framebuffer_object = false;
    bool framebuffer_blit = false;
    bool framebuffer_multisample = false;
    bool texture_shader = false;
    bool texture_shader_2 = false;
    bool texture_shader_3 = false;
    bool generate_mipmap = false;
    ShaderObjectSupport shader_object_support;
    bool depth_texture = false;
    bool shadow = false;
    bool fragment_program_shadow = false;
    bool occlusion_query = false;
    bool texture_lod_bias = false;
    bool apple_fence = false;
    bool flush_buffer_range = false;
    bool depth_buffer_float = false;
    bool packed_depth_stencil = false;
    bool pixel_buffer_object = false;
    bool sync_objects = false;
    bool sampler_objects = false;
    bool buffer_storage = false;
    bool separate_shader_objects = false;
    bool debug_output = false;
    std::int32_t max_texture_size = 0;
    std::int32_t max_cube_map_texture_size = 0;
    std::int32_t max_texture_image_units = 0;
    std::int32_t max_combined_texture_image_units = 0;
    std::int32_t max_3d_texture_size = 0;
    std::int32_t max_array_texture_layers = 0;
    std::int32_t max_varying_vectors = 0;
    std::int32_t max_elements_vertices = 0;
    std::int32_t max_elements_indices = 0;
    std::int32_t max_color_attachments = 0;
    float max_texture_lod_bias = 0;
    std::int32_t max_texture_max_anisotropy = 0;

    explicit OpenGLCapabilities(bool core);
    void initialize_defaults();
    void initialize_texture_compression();
    void initialize_texture_features();
    void initialize_draw_elements();
    void initialize_texture_storage();
    void initialize_debug_output();
    void initialize_buffer_objects();
    void initialize_vertex_array_objects();
    void initialize_uniform_buffer_objects();
    void initialize_framebuffer_objects();
    void initialize_sampler_objects();
    bool validate_shader_resource_limits();
    void initialize_occlusion_queries();
    void initialize_fences();
    void measure_read_pixels_formats(BackBufferSize const* size);
    bool initialize(BackBufferSize const* size);
    void detect_vendor();
    void log_driver_strings();
    bool extension_supported(char const* name) const;
    void log_extensions() const;
    void query_core_limits();
    void initialize_buffer_storage();
    void initialize_separate_shader_objects();
    void query_texture_unit_limits();
    void detect_shading_language_version();
};
}

namespace engine {
struct TextureBinding;
struct TextureImage;
struct ShaderDefines;
}

namespace engine::opengl {
struct GL3Program;
struct GLReadColorPixelsCache;

struct OpenGLRenderer : Renderer {
    static OpenGLRenderer*& instance();

    OpenGLRenderer();
    ~OpenGLRenderer() override = 0;
    bool is_software_renderer() override;
    bool init(RendererFeatures const* features, VirtualRealityDevice* display) override;
    void deinit() override;
    void resize_back_buffer(BackBufferSize const* size, std::int32_t resize_type) override;
    void get_vector(RendererVector type, float* value) const override;
    void get_integer(RendererInteger type, std::int32_t* value) const override;
    bool get_boolean(RendererBoolean type) const override;
    void get_name(RendererName type, std::string* name) const override;
    FrameLatencyMode set_frame_latency_mode(FrameLatencyMode mode) override;
    bool setup_pass_shader(JobState& job, Material* material, UniversalRenderProgram const& universal, RenderPass const& pass,
                           RendererShaderSetup& setup, void* pass_setup, RenderProgram& commands) override;
    std::shared_ptr<IndexBuffer> create_index_buffer(bool pooled) override;
    std::shared_ptr<VertexBuffer> create_shader_vertex_buffer(VertexFormat const* format, VertexBufferUsage const* usage) override;
    IntrusivePointer<RenderPassObject> create_render_pass_object(RenderPassState const& state) override;
    IntrusivePointer<FrameBuffer> create_frame_buffer(FrameBufferUsage usage) override;
    std::shared_ptr<RenderBuffer> create_render_buffer(PixelFormat format, bool srgb, gui::Size const* size, std::uint8_t msaa) override;
    std::unique_ptr<ReadColorPixelsCache> create_pixel_buffer_object() override;
    OwnedDynamicDraw create_dynamic_draw() override;
    std::shared_ptr<Texture> create_texture(std::int32_t side_count, TextureImageLevels const* sides, TextureFlag* flags,
                                            std::uint8_t msaa) override;
    std::unique_ptr<OcclusionQuery> create_occlusion_query(QueryType type) override;
    void set_frame_logging(std::uint32_t const* flags) override;
    void initialize_device_state(BackBufferSize const* window_size, BackBufferSize const* size) override;
    void release_resources() override;
    virtual std::uint32_t gpu_processing_flags() const;

    bool create_device_objects(BackBufferSize const* size);
    GLenum texture_internal_format(PixelFormat format, TextureFlag const* flags) const;

    OpenGLCapabilities capabilities;
    PixelFormat back_buffer_format = PixelFormat::none;
    bool modern_profile = false;
    OpenGLRendererClass renderer_class = OpenGLRendererClass::none;
    std::shared_ptr<Shader> border_shader;
    std::shared_ptr<Shader> frame_buffer_blit_shader;
    std::vector<GLuint> free_texture_names;
    void blit_frame_buffer(RendererContext* context, GLFrameBuffer* source, GLFrameBuffer* target, std::int32_t x, std::int32_t y, std::int32_t width,
                           std::int32_t height, std::array<std::int32_t, 2> const* destination, bool restore_target);
    void draw_mirror(RendererContext* context, GLFrameBuffer* frame_buffer, MirrorMode mode, gui::Rect const& viewport);
    void draw_frame_buffer_texture(RendererContext* context, GLFrameBuffer* frame_buffer, gui::Rect const& viewport, gui::Rect const& rectangle);
    std::int32_t sample_count(GLFrameBuffer const* frame_buffer);
    IntrusivePointer<GLFrameBuffer> resolve_samples(GLFrameBuffer const* source, gui::Size const& size, GLuint source_name);
    void draw_borders(RendererContext* context, gui::Rect const& rectangle, std::int32_t width, std::int32_t height);
    bool create_high_level_program(JobState& job, RenderPass const& pass, RendererShaderSetup const& setup, std::shared_ptr<GL3Program>& program);
    bool load_low_level_pass_program(JobState& job, RenderPass const& pass, RendererShaderSetup const& setup, std::shared_ptr<GL3Program>& program);
    void write_texture_binding(RendererShaderSetup& setup, RenderProgram& commands, TextureBinding const& binding);
    void write_draw(RendererShaderSetup& setup, RenderProgram& commands, RenderPass const& pass, std::shared_ptr<GL3Program> const& program,
                    ShaderFlag flags);
    bool upload_level(GLenum target, GLint level, GLenum internal_format, TextureImage const* image) const;
    bool upload_array_level(GLint level, GLenum internal_format, TextureImage const* image, std::int32_t layer, std::int32_t layer_count) const;
    bool swaps_red_and_blue(GLenum internal_format) const;
    std::shared_ptr<RenderBuffer> created_render_buffer(PixelFormat pixel_format, bool srgb, gui::Size const* size, std::uint8_t msaa);
    void render_frame(VirtualRealityDevice* display);

private:
    static char const* gl_enum_name(GLenum value, bool primitive_type);
    static bool flush_context(RendererContext* context);
    static void present_context(RendererContext* context);
    static void create_screen_shader(JobState& job, std::shared_ptr<Shader>& target, char const* shader_core, bool textured);
    std::shared_ptr<GL3Program> load_low_level_program(JobState& job, RenderPass const& pass, ShaderDefines& vertex_defines, char const* vertex_text,
                                                       FilePath const& fragment_path, ShaderDefines& fragment_defines, ShaderFlag const* flags,
                                                       char const* fragment_text);
    void set_window_matrices(float width, float height);
    static void textured_vertex(DynamicDraw* draw, float u, float v, float x, float y);
    static void border_quad(DynamicDraw* draw, float left, float bottom, float right, float top);
    static GLint wrap_mode(TextureFlag flags, TextureFlag clamp_flag);
    [[noreturn]] static void report_image_format(char const* prefix, PixelFormat format);
    void require_modern_profile(char const* message) const;
    static bool depth_upload_failed(GLenum target, GLenum internal_format, GLsizei width, GLsizei height);
    static void log_depth_fallback(char const* message);
    void upload_depth(GLenum target, GLenum internal_format, TextureImage const* image) const;
    static PixelFormat first_color_format(GLFrameBuffer const* frame_buffer);
    static bool needs_resolve(std::int32_t source_samples, std::int32_t target_samples, gui::Size const& source_size, gui::Size const& target_size,
                              GLuint source_name, GLuint target_name);
};

struct GLFrameBuffer;
}
