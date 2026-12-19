#pragma once

#include "engine/back_buffer_size.hpp"
#include "engine/dx11/direct3d11.hpp"
#include "engine/dx11/direct3d11_blend_state_singleton.hpp"
#include "engine/dx11/direct3d11_depth_stencil_state_cache.hpp"
#include "engine/dx11/direct3d11_rasterizer_state_cache.hpp"
#include "engine/dx11/direct3d11_render_program.hpp"
#include "engine/dx11/direct3d11_renderer_context.hpp"
#include "engine/dx11/direct3d11_shader.hpp"
#include "engine/dx11/direct3d11_shared_sampler_state.hpp"
#include "engine/dx11/shader_reflection.hpp"
#include "engine/environment_state.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/renderer.hpp"
#include "engine/universal_render_program.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace engine {
struct GameObject;
struct FilePath;
struct JobState;
struct RenderPass;
struct RenderProgram;
struct RendererShaderSetup;
struct ShaderDefines;
struct TextureBinding;
struct TextureImage;
struct VertexBufferBindSetup;
enum class BlendFactor : std::uint8_t;
enum class CompareFunction : std::uint8_t;
}

namespace engine::dx11 {

struct Direct3D11FrameBuffer;

struct Direct3D11Renderer : Renderer {
    static constexpr std::size_t FRAME_LATENCY_QUERY_COUNT = 3;
    static constexpr std::size_t DYNAMIC_INDEX_BUFFER_COUNT = 12;
    static constexpr std::size_t ENVIRONMENT_BUFFER_COUNT = 7;
    static constexpr std::size_t SHADER_RESOURCE_SLOT_COUNT = 16;
    static constexpr std::size_t VERTEX_BUFFER_SLOT_COUNT = 2;
    static constexpr std::size_t CONSTANT_BUFFER_VECTORS = 0x400;
    static constexpr std::uint32_t DYNAMIC_INDEX_BUFFER_BYTES = 0x1fff8;
    static constexpr std::uint64_t GENERATED_INDEX_COUNT = 0xffff;
    static constexpr std::uint32_t GENERATED_INDEX_BUFFER_BYTES = 0x20000;
    static constexpr std::uint32_t INSTANCE_VERTEX_STRIDE = 0x60;
    static constexpr std::uint32_t INSTANCE_VERTEX_BUFFER_BYTES = 96000;
    static constexpr std::uint32_t QUAD_VERTEX_BUFFER_BYTES = 0x50;
    static constexpr std::uint32_t CUSTOM_POLYGON_OFFSET_FLAG = 0x1;
    static constexpr std::uint32_t NO_DEPTH_WRITE_FLAG = 0x2;
    static constexpr std::uint32_t STENCIL_TEST_FLAG = 0x4;
    static constexpr std::uint32_t NO_BACK_FACE_CULL_FLAG = 0x8;
    static constexpr std::uint32_t STRICT_VERTEX_SHADER_FLAG = 0x10000;
    static constexpr std::uint32_t STRICT_PIXEL_SHADER_FLAG = 0x20000;
    static constexpr std::uint32_t UNOPTIMIZED_VERTEX_SHADER_FLAG = 0x40000;
    static constexpr std::uint32_t UNOPTIMIZED_PIXEL_SHADER_FLAG = 0x80000;
    static constexpr std::uint32_t DEBUG_SHADER_FLAG = 0x80000000;
    static constexpr std::uint32_t REPORT_WARNINGS_FLAG = 0x40000000;
    static constexpr std::size_t MAXIMUM_COLOR_ATTACHMENTS = 5;
    static constexpr std::uint32_t MAXIMUM_BIND_SETUP_ATTRIBUTES = 0x20;
    static constexpr std::array<std::uint16_t, ENVIRONMENT_BUFFER_COUNT> ENVIRONMENT_BUFFER_VECTORS = {0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 0x400};

    static Direct3D11Renderer*& instance();
    static std::mutex& creation_mutex();
    static std::uint32_t screen_pixel_color_under_cursor();
    static DXGI_FORMAT texture_format(bool bgra, PixelFormat format, TextureFlag const* flags);
    static std::int8_t texture_filter(TextureFlag const* flags);
    static void depth_stencil_bits(DXGI_FORMAT format, std::int32_t* depth_bits, std::int32_t* stencil_bits);
    static bool is_bgra_format(DXGI_FORMAT format);
    static D3D11_SUBRESOURCE_DATA subresource_data(TextureImage const* image, DXGI_FORMAT format, TextureImage* converted);

    Direct3D11Renderer();
    ~Direct3D11Renderer() override;

    RendererContext* get_context(bool* needs_lock) const override;
    bool init(RendererFeatures const* features, VirtualRealityDevice* display) override;
    void deinit() override;
    void resize_back_buffer(BackBufferSize const* size, std::int32_t resize_type) override;
    void get_vector(RendererVector type, float* value) const override;
    void get_integer(RendererInteger type, std::int32_t* value) const override;
    bool get_boolean(RendererBoolean type) const override;
    void get_name(RendererName type, std::string* name) const override;
    FrameLatencyMode set_frame_latency_mode(FrameLatencyMode mode) override;
    void invalidate_render_state_cache() override;
    bool setup_pass_shader(JobState& job, Material* material, UniversalRenderProgram const& universal, RenderPass const& pass, RendererShaderSetup& setup,
                           void* pass_setup, RenderProgram& commands) override;
    std::shared_ptr<IndexBuffer> create_index_buffer(bool pooled) override;
    std::shared_ptr<VertexBuffer> create_shader_vertex_buffer(VertexFormat const* format, VertexBufferUsage const* usage) override;
    IntrusivePointer<RenderPassObject> create_render_pass_object(RenderPassState const& state) override;
    IntrusivePointer<FrameBuffer> create_frame_buffer(FrameBufferUsage usage) override;
    std::shared_ptr<RenderBuffer> create_render_buffer(PixelFormat format, bool srgb, gui::Size const* size, std::uint8_t msaa) override;
    std::unique_ptr<ReadColorPixelsCache> create_pixel_buffer_object() override;
    OwnedDynamicDraw create_dynamic_draw() override;
    std::shared_ptr<Texture> create_texture(std::int32_t side_count, TextureImageLevels const* sides, TextureFlag* flags, std::uint8_t msaa) override;
    std::unique_ptr<OcclusionQuery> create_occlusion_query(QueryType type) override;
    void enumerate_display_modes() override;

    bool can_create_window() const;
    void reset_render_states();
    bool create_swap_chain(HWND window, BackBufferSize const* window_size, bool vertical_sync_requested, bool depth_buffer,
                           std::uint8_t multisample_quality);
    void finish_window_creation(BackBufferSize const* window_size);
    void release_window_objects();
    void release_swap_chain();
    void recreate_back_buffer(std::int32_t reason, char const* reason_text);
    void copy_window_to_back_buffer();
    void present_frame(std::vector<void (*)()> const& before_hooks, std::vector<void (*)()> const& after_hooks);
    void on_activation_changed(bool active);
    void apply_dirty_states();
    void apply_rasterizer_state();
    void apply_depth_stencil_state();
    void invalidate_pipeline_bindings();
    void unbind_vertex_buffer(ID3D11Buffer const* buffer);
    void unbind_index_buffer(ID3D11Buffer const* buffer);
    void bind_texture(std::uint32_t slot, std::uint32_t sampler_slot, ID3D11ShaderResourceView* view, Direct3D11SharedSamplerState const* sampler);
    void create_event_query(Microsoft::WRL::ComPtr<ID3D11Query>& query) const;
    DXGI_SAMPLE_DESC multisample_description(std::uint8_t* quality) const;
    std::int32_t current_depth_bits() const;
    std::int32_t current_stencil_bits() const;
    bool supports_discard() const;
    void apply_unused_state_resets(std::uint32_t wanted);
    void update_state_constants(Direct3D11RenderProgram const& program);
    void write_local_constants(std::vector<Direct3D11RenderProgram::LocalConstant> const& constants, std::vector<Vector4<float>>& shadow,
                               float fade, bool& dirty);
    static void write_environment_constants(std::vector<Direct3D11RenderProgram::EnvironmentConstant> const& constants,
                                            std::vector<Vector4<float>>& shadow, GameObject const* object, bool& dirty);
    void write_object_constants(Direct3D11RenderProgram const& program, GameObject const* object);

    template <typename ShaderInterface>
    std::shared_ptr<Direct3D11Shader<ShaderInterface>> load_low_level_shader(JobState& job, ShaderStage stage, FilePath const& path,
                                                                             ShaderDefines& defines, char const* text, ShaderFlag flags);
    template <typename ShaderInterface>
    std::shared_ptr<Direct3D11ShaderProxy<ShaderInterface>> create_high_level_proxy(JobState& job, std::string const& source,
                                                                                    HighLevelShaderLanguage language, std::uint32_t flags,
                                                                                    char const* entry, char const* unsupported_message);
    static void write_pass_states(RenderPass const& pass, RenderProgram& commands, Direct3D11BlendStateSingleton::Description& blend,
                                  Direct3D11RenderProgram& program);
    void write_high_level_env_bindings(JobState& job, RenderPass const& pass, bool native_description,
                                       Direct3D11Shader<ID3D11VertexShader>* vertex_shader, Direct3D11Shader<ID3D11PixelShader>* pixel_shader);
    void write_sampler_bindings(JobState& job, RenderPass const& pass, bool native_description, Direct3D11Shader<ID3D11PixelShader>* pixel_shader,
                                RendererShaderSetup& setup, Direct3D11RenderProgram& program);
    void write_texture_bindings(JobState& job, RenderPass const& pass, bool native_description, Direct3D11Shader<ID3D11PixelShader>* pixel_shader,
                                RendererShaderSetup& setup, RenderProgram& commands);
    static void write_texture_command(RendererShaderSetup& setup, RenderProgram& commands, TextureBinding const& binding, std::uint32_t texture_register,
                                      bool with_sampler);
    static std::uint32_t bind_setup_attribute_mask(JobState& job, VertexBufferBindSetup const& bind_setup);
    static void write_stage_constants(ShaderReflection const& reflection, std::vector<EnvironmentState> const& states,
                                      std::vector<StateParameterUsage> const& locals, std::vector<StateParameterUsage> const& fades,
                                      std::vector<QueueParameter> const& queue_parameters, std::size_t stage, ShaderFlag flags,
                                      Direct3D11RenderProgram& program, RenderProgram& commands, char const* stage_name, char const* debug_format);
    static std::vector<Direct3D11RenderProgram::EnvironmentConstant> environment_constants(ShaderReflection const& reflection,
                                                                                         std::vector<EnvironmentState> const& states, bool object_states);
    static D3D11_COMPARISON_FUNC comparison_function(CompareFunction function);
    static D3D11_STENCIL_OP stencil_operation(StencilOperation operation);
    static D3D11_BLEND color_blend(BlendFactor factor);
    static D3D11_BLEND alpha_blend(BlendFactor factor);

    mutable Direct3D11RendererContext context;
    Microsoft::WRL::ComPtr<ID3D11Device> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> device_context;
    Microsoft::WRL::ComPtr<IDXGIDevice1> dxgi_device;
    Microsoft::WRL::ComPtr<ID3D11Device1> device1;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext1> device_context1;
    Microsoft::WRL::ComPtr<IDXGISwapChain> swap_chain;
    DXGI_SWAP_CHAIN_DESC swap_chain_description = {};
    D3D_FEATURE_LEVEL feature_level{};
    std::uint32_t direct3d11_1_options = 0;
    std::string adapter_name;
    bool platform_initialized = false;
    bool bgra_supported = false;
    bool nvidia_adapter = false;
    bool amd_adapter = false;
    bool intel_adapter = false;
    bool discard_seen_by_driver = false;
    bool constant_buffer_offsetting = false;
    bool concurrent_creates = false;
    bool alternate_frame_rendering = false;
    std::int32_t alternate_frame_rendering_gpu_count = 1;
    std::int32_t alternate_frame_rendering_frame = 0;
    std::uint32_t maximum_texture_size = 0;
    std::uint32_t maximum_cube_map_size = 0;
    std::uint32_t maximum_anisotropy = 0;
    std::uint32_t maximum_primitive_count = 0;

    HWND window_handle = nullptr;
    bool window_created = false;
    bool head_mounted_display_attached = false;
    bool swap_chain_transition_active = false;
    bool present_active = false;
    bool tearing_supported = false;
    bool flip_model = false;
    bool vertical_sync = false;
    bool default_depth_buffer = false;
    DXGI_FORMAT back_buffer_format = DXGI_FORMAT_R8G8B8A8_UNORM;
    std::uint8_t multisample_mode = 0;
    std::vector<DXGI_SAMPLE_DESC> multisample_modes;
    BackBufferSize windowed_back_buffer_size;
    BackBufferSize requested_back_buffer_size;
    std::int32_t requested_resize_type = 0;
    std::array<std::uint8_t, 3> window_background_color = {};
    Microsoft::WRL::ComPtr<ID3D11Texture2D> window_texture;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> default_render_target_view;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilView> default_depth_stencil_view;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> default_depth_stencil_buffer;
    std::int32_t default_depth_bits = 0;
    std::int32_t default_stencil_bits = 0;

    std::array<Microsoft::WRL::ComPtr<ID3D11Query>, FRAME_LATENCY_QUERY_COUNT> frame_latency_queries;
    std::array<std::uint8_t, FRAME_LATENCY_QUERY_COUNT> frame_latency_pending = {};
    std::int32_t frame_latency_index = 0;

    std::array<Microsoft::WRL::ComPtr<ID3D11Buffer>, DYNAMIC_INDEX_BUFFER_COUNT> dynamic_index_buffers;
    std::array<std::uint64_t, DYNAMIC_INDEX_BUFFER_COUNT> dynamic_index_buffer_positions = {};
    std::int32_t dynamic_index_buffer_index = 0;
    Microsoft::WRL::ComPtr<ID3D11Buffer> generated_index_buffer;
    Microsoft::WRL::ComPtr<ID3D11Buffer> instance_vertex_buffer;
    std::uint32_t instance_vertex_position = 0;

    Microsoft::WRL::ComPtr<ID3D11SamplerState> point_clamp_sampler;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> linear_clamp_sampler;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> quad_input_layout;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> quad_vertex_shader;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> quad_texture_pixel_shader;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> quad_black_pixel_shader;
    Microsoft::WRL::ComPtr<ID3D11Buffer> quad_vertex_buffer;
    std::shared_ptr<Direct3D11BlendStateSingleton> quad_blend_state;
    Microsoft::WRL::ComPtr<ID3D11Buffer> state_constant_buffer;
    std::array<Microsoft::WRL::ComPtr<ID3D11Buffer>, ENVIRONMENT_BUFFER_COUNT> vertex_environment_buffers;
    std::array<Microsoft::WRL::ComPtr<ID3D11Buffer>, ENVIRONMENT_BUFFER_COUNT> pixel_environment_buffers;
    std::vector<Vector4<float>> vertex_constant_shadow = std::vector<Vector4<float>>(CONSTANT_BUFFER_VECTORS);
    std::vector<Vector4<float>> pixel_constant_shadow = std::vector<Vector4<float>>(CONSTANT_BUFFER_VECTORS);
    bool vertex_constants_dirty = false;
    bool pixel_constants_dirty = false;
    Vector4<float> light_direction = {.x = 0, .y = 0, .z = 0, .w = 1};
    Vector4<float> light_color = {};
    bool instanced_drawing = false;
    std::int32_t instance_count = 0;
    std::array<Microsoft::WRL::ComPtr<ID3D11Query>, DYNAMIC_INDEX_BUFFER_COUNT> dynamic_index_buffer_queries;

    ID3D11Buffer* bound_index_buffer = nullptr;
    std::array<ID3D11ShaderResourceView*, SHADER_RESOURCE_SLOT_COUNT> bound_shader_resources = {};
    std::array<Direct3D11SharedSamplerState const*, SHADER_RESOURCE_SLOT_COUNT> bound_samplers = {};
    std::array<ID3D11Buffer*, VERTEX_BUFFER_SLOT_COUNT> bound_vertex_buffers = {};
    ID3D11Buffer* bound_vertex_constant_buffer = nullptr;
    ID3D11Buffer* bound_pixel_constant_buffer = nullptr;
    ID3D11VertexShader* bound_vertex_shader = nullptr;
    ID3D11PixelShader* bound_pixel_shader = nullptr;
    D3D11_PRIMITIVE_TOPOLOGY bound_topology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    ID3D11InputLayout* bound_input_layout = nullptr;
    ID3D11BlendState* bound_blend_state = nullptr;

    std::vector<std::weak_ptr<Direct3D11BlendStateSingleton>> blend_states;
    std::vector<std::weak_ptr<Direct3D11SharedSamplerState>> sampler_states;
    Direct3D11RasterizerStateCache rasterizer_states;
    Direct3D11DepthStencilStateCache depth_stencil_states;
    Direct3D11RasterizerStateCache::Key rasterizer_key;
    Direct3D11DepthStencilStateCache::Key depth_stencil_key;
    std::uint32_t state_flags = 0;
    UINT stencil_reference = 0;
    std::int32_t polygon_offset_bias = 0;
    float polygon_offset_slope = 0;
    bool rasterizer_dirty = false;
    bool depth_stencil_dirty = false;
    D3D11_VIEWPORT viewport = {};
    Direct3D11FrameBuffer* current_render_target = nullptr;
    std::uint32_t clear_color = 0;
    std::array<float, 4> clear_color_values = {};

private:
    void detect_adapter();
    void create_device_objects();
    void enumerate_multisample_modes();
    void create_default_depth_buffer(BackBufferSize const* size, DXGI_SAMPLE_DESC const& samples);
    void fill_swap_chain_flags(bool exclusive, bool vertical_sync_enabled);
    void release_pipeline_objects();
    void create_render_target_view();
    void factory_of_device(Microsoft::WRL::ComPtr<IDXGIFactory>& factory) const;
    UINT buffer_count(bool exclusive, bool vertical_sync_enabled) const;
    static bool renderable_texture_format(ID3D11Device* device, DXGI_FORMAT format, bool blendable);
    static bool depth_stencil_texture_format(ID3D11Device* device, DXGI_FORMAT format);
};

}
