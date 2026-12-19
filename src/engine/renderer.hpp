#pragma once

#include "engine/back_buffer_size.hpp"
#include "engine/created_timer.hpp"
#include "engine/cursor_capture.hpp"
#include "engine/display_mode.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/flags.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/fullscreen_mode.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/pixel_format.hpp"
#include "engine/index_buffer.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/key_code.hpp"
#include "engine/light_environment_valid_bit.hpp"
#include "engine/occlusion_query.hpp"
#include "engine/read_color_pixels_cache.hpp"
#include "engine/render_pass_object.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_features.hpp"
#include "engine/texture.hpp"
#include "engine/timer.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/shader_flag.hpp"
#include "engine/vector.hpp"
#include "engine/window_mode.hpp"
#include "engine/window_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
inline constexpr std::int32_t GLOBAL_TEXTURE_SLOT = 0x2f;
struct IndexBuffer;
struct OcclusionQuery;
struct ReadColorPixelsCache;
struct VertexBuffer;
struct LightEntity;
struct MatrixState;
struct SceneMatrixState;
struct SharedResourceClass;
struct SharedResourceKey;
struct ShaderDefines;
struct ShaderSetupPass;
enum class ShaderStage : std::int32_t;
enum class MatrixStateBit : std::uint16_t;

namespace lowlevelshader {
enum class ProgramParameterBinding : std::int32_t;
}

struct AbstractInput;
struct Bitmap;
struct VirtualRealityDevice;
struct ApplicationCallbackHandler;
struct JobState;
struct Material;
struct RenderBuffer;
struct RenderPass;
enum class RenderPassKind : std::uint32_t;
enum class FogOption : std::uint8_t;
enum class LightOption : std::uint8_t;
enum class ShaderPlatform : std::int32_t;
enum class SortOrder : std::uint8_t;
enum class QueryType : std::uint8_t;
enum class CurrentMatricesFlag;
struct RendererLight;
struct RenderProgram;
struct RendererContext;
struct RendererShaderSetup;
struct UniversalRenderProgram;
struct FilePath;
struct RenderPassOptions;
struct ShaderCore;
struct ShaderProgram;
struct VertexAttributeArrays;
struct VertexFormat;
enum class VertexBufferUsage : std::uint8_t;

void generate_transparent_face_indices(std::uint64_t first, std::uint64_t count, std::uint16_t* destination);

struct Texture;
struct TextureImageLevels;

struct AbstractInput;

enum class FrameLatencyMode : std::uint8_t {
    none = 0,
    single_buffered = 1,
    double_buffered = 2,
    triple_buffered = 3,
};

enum class RendererBoolean : std::uint32_t {
    screen_saver_allowed = 0,
    document_edited = 1,
    report_mouse_outside_window = 2,
    relative_mouse = 3,
    application_active = 4,
    busy = 5,
    fullscreen = 6,
    multisampling = 7,
    multisample_textures = 8,
    texture_fetch = 9,
    frame_buffer_objects = 10,
    depth_textures = 11,
    non_power_of_two_textures = 12,
    bgra_read_preferred = 13,
    bgra_upload_preferred = 14,
    seamless_cube_maps = 15,
    s3tc_compression = 16,
    red_green_textures = 17,
    bgr5x1_textures = 18,
    bgr5a1_textures = 19,
    automatic_mipmaps = 20,
    hardware_shadow_mapping = 21,
    hardware_shadow_mapping_pcf = 22,
    separate_sampler_registers = 23,
    direct3d_9 = 24,
    direct3d_11 = 25,
    opengl = 27,
    persistent_stream_buffers = 28,
    persistent_pixel_buffers = 29,
    texture_lod_bias = 31,
    polygon_offset = 32,
    depth_buffer_float = 33,
    amd_vendor = 34,
    nvidia_vendor = 35,
    apple_vendor = 36,
    vertex_buffer_pooling_disabled = 37,
    rgb10a2_render_targets = 39,
    compact_deferred_formats = 40,
    mrt_srgb_write_detection = 41,
    instancing = 42,
    vulkan = 44,
};

enum class RendererInteger : std::uint32_t {
    maximum_texture_units = 0,
    maximum_texture_size = 1,
    maximum_primitive_count = 2,
    maximum_cube_map_size = 3,
    maximum_anisotropy = 4,
    multisample_mode_count = 5,
    multisample_samples = 6,
    multisample_mode = 7,
    maximum_varying_vectors = 8,
    opengl_version = 11,
    maximum_color_attachments = 12,
    maximum_array_layers = 13,
};

enum class RendererVector : std::uint32_t {
    window_background_color = 0,
    half_texel_view_offset = 1,
    pixel_center_offset = 2,
};

enum class RendererName : std::uint32_t {
    full = 0,
    short_name = 1,
    device = 2,
};

struct Renderer {
    static constexpr std::uint32_t MAX_VERTEX_ATTRIB_ARRAYS = 16;

    static Renderer*& instance();
    static std::unique_ptr<Renderer>& owned_instance();
    static void trigger_pending_frame();

    static inline std::int32_t pending_frames = 0;

    explicit Renderer(std::uint32_t const* conventions);
    virtual ~Renderer() = 0;
    virtual RendererContext* get_context(bool* needs_lock) const = 0;
    virtual void* empty_object();
    virtual bool is_software_renderer();
    virtual DisplayMode get_desktop_display_mode() const = 0;
    virtual DisplayMode get_current_display_mode() const = 0;
    virtual bool init(RendererFeatures const* features, VirtualRealityDevice* display) = 0;
    virtual void deinit() = 0;
    virtual bool create_window(char const* title, WindowMode mode, std::uint32_t const* flags, std::int64_t, bool,
                               gui::Rect const* rectangle, std::uint8_t multisample_quality) = 0;
    virtual bool destroy_window(bool keep_context) = 0;
    virtual void resize_back_buffer(BackBufferSize const* size, std::int32_t resize_type) = 0;
    virtual void minimize_window() = 0;
    virtual CreatedTimer create_timer(std::int32_t interval_milliseconds, TimerCallback callback) = 0;
    virtual void wake_up() = 0;
    virtual void post_message(RefObject* message) = 0;
    virtual void get_cursor_capture(CursorCapture* capture) const = 0;
    virtual void set_cursor_position(gui::Point position) = 0;
    virtual IntrusivePointer<gui::SystemCursor> create_system_cursor(gui::SystemCursorType type) = 0;
    virtual IntrusivePointer<gui::SystemCursor> create_image_cursor(Bitmap const* bitmap, std::int32_t hot_spot_x, std::int32_t hot_spot_y) = 0;
    virtual void set_cursor(RefObject* cursor) = 0;
    virtual void show_cursor() = 0;
    virtual void hide_cursor() = 0;
    virtual std::int32_t get_cursor_hide_count() const = 0;
    virtual BackBufferSize get_back_buffer_size() const = 0;
    virtual void get_window_rectangle(gui::Rect* rectangle, WindowState* state) const = 0;
    virtual void set_window_state(gui::Rect const* rectangle, WindowState state);
    virtual void set_title_suffix(char const* suffix) = 0;
    virtual void get_vector(RendererVector type, float* value) const;
    virtual void get_integer(RendererInteger type, std::int32_t* value) const;
    virtual bool get_boolean(RendererBoolean type) const;
    virtual void set_boolean(RendererBoolean type, bool value);
    virtual void get_name(RendererName type, std::string* name) const;
    virtual bool process_messages(bool wait) = 0;
    virtual void discard_mouse_moved_event() = 0;
    virtual void post_close_request() = 0;
    virtual std::int32_t run() = 0;
    virtual void quit(std::int32_t code) const = 0;
    virtual void set_progress_indicator(float progress, bool visible);
    virtual void create_controller_input();
    virtual FrameLatencyMode set_frame_latency_mode(FrameLatencyMode mode) = 0;
    virtual void invalidate_render_state_cache();
    virtual void create_shader_pipelines(JobState& job);
    virtual std::uint32_t pixel_color_under_cursor() = 0;
    virtual bool setup_pass_shader(JobState& job, Material* material, UniversalRenderProgram const& universal, RenderPass const& pass,
                                   RendererShaderSetup& setup, void* pass_setup, RenderProgram& commands) = 0;
    virtual std::shared_ptr<IndexBuffer> create_index_buffer(bool pooled) = 0;
    virtual std::shared_ptr<VertexBuffer> create_shader_vertex_buffer(VertexFormat const* format, VertexBufferUsage const* usage) = 0;
    virtual IntrusivePointer<RenderPassObject> create_render_pass_object(RenderPassState const& state) = 0;
    virtual IntrusivePointer<FrameBuffer> create_frame_buffer(FrameBufferUsage usage) = 0;
    virtual std::shared_ptr<RenderBuffer> create_render_buffer(PixelFormat format, bool srgb, gui::Size const* size, std::uint8_t msaa) = 0;
    virtual std::unique_ptr<ReadColorPixelsCache> create_pixel_buffer_object() = 0;
    virtual OwnedDynamicDraw create_dynamic_draw() = 0;
    virtual std::shared_ptr<Texture> create_texture(std::int32_t side_count, TextureImageLevels const* sides, TextureFlag* flags,
                                                              std::uint8_t msaa) = 0;
    virtual std::unique_ptr<OcclusionQuery> create_occlusion_query(QueryType type) = 0;
    virtual void set_frame_logging(std::uint32_t const* flags);
    virtual void log_frame_statistics();
    virtual void enumerate_display_modes() = 0;
    virtual void initialize_device_state(BackBufferSize const* window_size, BackBufferSize const* size);
    virtual void release_resources();

    bool validate_render_buffer_parameters(PixelFormat format, bool srgb, gui::Size const* size, std::uint8_t msaa) const;
    bool validate_texture_parameters(std::int32_t side_count, TextureImageLevels const* sides, TextureFlag const* flags, std::uint8_t msaa) const;
    void set_screen_layout(std::array<std::int32_t, 2> const* window_size, gui::Rect const* screen_viewport);

    std::unique_ptr<AbstractInput> controller_input;
    void half_texel_view_matrix(Matrix4x3rm<float>* matrix);
    std::unique_ptr<RenderPass> create_render_pass(JobState& job, ShaderProgram* program, ShaderCore const* core, Material* material, FilePath const& directory,
                                                   RenderPassKind pass, std::uint32_t shadow, FogOption fog, LightOption light,
                                                   UniversalRenderProgram& universal_program, RenderPassOptions const& options,
                                                   VertexAttributeArrays& attributes);
    bool can_create_shader(ShaderProgram const& program);
    bool convert_shader_program(JobState& job, ShaderProgram* program, Material* material, FilePath const& directory, ShaderFlag* flags,
                                UniversalRenderProgram& universal_program);
    bool validate_shader_program(ShaderProgram* program, std::vector<std::string>& errors);
    bool setup_source_shader(JobState& job, Material* material, UniversalRenderProgram& program, RendererShaderSetup& setup);
    bool setup_program_shader(JobState& job, ShaderProgram* program, Material* material, FilePath const& directory, ShaderFlag* flags,
                              std::int32_t maximum_bone_count, RendererShaderSetup& setup);
    bool instance_rendering(ShaderProgram const& program, UniversalRenderProgram const& universal_program, ShaderFlag attribute_flags);
    bool compile_pass_commands(JobState& job, Material* material, UniversalRenderProgram& program, RenderPass& pass, RendererShaderSetup& setup,
                               ShaderSetupPass& pass_setup);
    ShaderPlatform shader_platform(std::int32_t* version) const;
    void prepare_shader_program(ShaderProgram* program) const;
    std::int64_t find_display_mode(std::vector<std::uint64_t> const* indices, gui::Size const* size, std::int32_t bits_per_pixel,
                                   std::int32_t refresh_rate) const;
    bool window_matches_display() const;
    static SortOrder universal_sort_order(ShaderProgram const& program, ShaderFlag conversion_flags);
    static void detect_mrt_srgb_write_behaviour(RendererContext* context);
    static void detect_msaa_sample_pattern(RendererContext* context);
    static void current_projection_matrix(Matrix4x4<float>* matrix);
    static void current_view_matrix(Matrix4x3rm<float>* matrix, bool* model_view_is_similarity);
    static void set_current_matrices(Matrix4x4<float> const* projection, Matrix4x3rm<float> const* view, CurrentMatricesFlag flags);
    static void add_matrix_request(std::int32_t, lowlevelshader::ProgramParameterBinding type, MatrixStateBit* request);
    static void define_deferred_normal_factor(ShaderDefines& vertex_defines, ShaderDefines& fragment_defines);
    static bool build_shader_resource_key(JobState& job, ShaderStage stage, FilePath const& path, ShaderDefines& defines, ShaderFlag const* flags,
                                          SharedResourceKey& key);

private:
    static void clear_light_view_bits(std::vector<RendererLight>& lights);
    static bool rejected(char const* message);
};

struct RendererConventions {
    static constexpr std::uint32_t texture_origin_upper_left = 0x1;
    static constexpr std::uint32_t depth_range_zero_to_one = 0x2;
    static constexpr std::uint32_t half_texel_offset = 0x4;
};

enum class MrtSrgbWriteBehaviour : std::uint8_t {
    unknown = 0,
    independent = 1,
    off_above_first = 2,
    same_as_first = 3,
};

enum class LightDirtyBit : std::uint16_t {
    position = 0x1,
    color = 0x2,
    cutoff = 0x4,
    cone = 0x8,
    attenuation_w = 0x10,
    constant_attenuation = 0x20,
    linear_attenuation = 0x40,
    quadratic_attenuation = 0x80,
    validated = 0x100,
    enabled = 0x200,
    range = 0x400,
    parameter_w = 0x800,
};

enum class LightStateBit : std::uint16_t {
    enabled = 0x1,
    position = 0x2,
    color = 0x4,
    attenuation = 0x8,
    cone = 0x10,
    cutoff = 0x20,
    attenuation_w = 0x40,
    range = 0x80,
    parameter_w = 0x100,
};
}

template <>
inline constexpr bool is_flag_enum<engine::LightDirtyBit> = true;

template <>
inline constexpr bool is_flag_enum<engine::LightStateBit> = true;

namespace engine {

struct RendererLight {
    Vector4<float> position;
    Vector4<float> transformed_position;
    Vector4<float> color;
    Vector4<float> attenuation;
    Vector4<float> spot_direction;
    Vector4<float> transformed_spot_direction;
    Vector4<float> range_parameters;
    Matrix4x4<float> transformation;
    std::shared_ptr<Texture const> texture;
    float spot_cutoff = 0;
    std::int32_t texture_slot_index = 0;
    LightDirtyBit dirty_bits{};
    LightStateBit state_bits{};

    RendererLight();
    RendererLight(RendererLight&& other) noexcept;
    RendererLight(RendererLight const&) = delete;
    RendererLight& operator=(RendererLight const&) = delete;
    RendererLight& operator=(RendererLight&&) = delete;
    ~RendererLight();
    void assign(RendererLight const& other);
    void update_spot(LightEntity const& light, Matrix4x4<float> const& model_view);
};

struct LightEntity;

void reset_light(RendererLight& light);
void update_point_light_parameters(RendererLight& state);

inline constexpr std::size_t GLOBAL_TEXTURE_COUNT = 63;

std::array<Vector4<float>, 12>& mutable_shadow_matrices_state();
std::array<Vector4<float>, 3>& mutable_shadow_consts_state();
std::array<Vector4<float>, 32>& mutable_program_environment_parameters();
std::uint32_t& shadow_gpu_count();
inline std::int32_t shadow_gpu_index = 0;
std::array<RendererLight const*, 3>& current_lights();
Vector4<float>& mutable_light_position_state();
LightEnvironmentValidBit& light_environment_valid();
Vector4<float>& mutable_fade_uniform();
Vector4<float>& mutable_clip_plane_state();
std::array<SharedResourceClass, 2>& renderer_resource_classes();
std::array<Vector4<float>, 4>& light_environment_vectors();

Vector4<float> const& light_position_state();
std::array<Vector4<float>, 4> const& proj_state();
std::array<Vector4<float>, 4> const& view_proj_state();
Vector4<float> const& clip_plane_state();
Vector4<float> const& view_world_pos_state();
std::array<Vector4<float>, 12> const& shadow_matrices_state();
std::array<Vector4<float>, 3> const& shadow_consts_state();
Vector4<float> const& fade_uniform();
Vector4<float>& scaled_sky_color_gain();
Vector4<float>& scaled_sky_color_base();
Vector2<float>& reflection_cube_map_mip_parameters();
bool& viewport_y_flipped();
bool& front_face_clockwise();
FullscreenMode& window_fullscreen_mode();
FrameLatencyMode& frame_latency_mode();
BackBufferSize& back_buffer_size();
ViewportRectangle& viewport_cache();
BackBufferSize& viewport_state_size();
ViewportRectangle& window_viewport();
ViewportRectangle& viewport_state_rectangle();
std::uint64_t& generated_index_first();
std::uint64_t& generated_index_end();
std::uint32_t& rendered_frame_count();
void call_pre_destroy_callback();
void call_post_create_callback(BackBufferSize const* window_size, BackBufferSize const* size);
ApplicationCallbackHandler*& renderer_listener();
ApplicationCallbackHandler* default_renderer_listener();
void set_renderer_listener(ApplicationCallbackHandler* listener);
VirtualRealityDevice*& head_mounted_display();

void set_global_texture(std::int32_t index, std::shared_ptr<Texture const> const& texture);
void release_global_textures(std::int32_t first, std::size_t count);
void register_renderer_object();
void unregister_renderer_object();

void report_not_implemented(char const* format, std::uint32_t value);
void report_not_implemented_yet(char const* format, ...);
bool is_key_pressed(KeyCode key);
bool is_scan_code_pressed(std::int32_t scan_code);
void set_key_pressed(KeyCode key, std::int32_t scan_code, bool pressed);

std::int32_t& renderer_object_count();

std::vector<DisplayMode>& display_modes();

std::int32_t find_nearest_size(std::vector<gui::Size> const& sizes, gui::Size const& size);

}
