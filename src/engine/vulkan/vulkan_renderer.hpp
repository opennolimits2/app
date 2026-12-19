#pragma once

#include "engine/back_buffer_size.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_probe.hpp"
#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_command_pool_resetter.hpp"
#include "engine/vulkan/vulkan_command_stream.hpp"
#include "engine/vulkan/vulkan_default_frame_buffer.hpp"
#include "engine/vulkan/vulkan_deletion_queue.hpp"
#include "engine/vulkan/vulkan_device.hpp"
#include "engine/vulkan/vulkan_device_object.hpp"
#include "engine/vulkan/vulkan_fallback_textures.hpp"
#include "engine/vulkan/vulkan_format_table.hpp"
#include "engine/vulkan/vulkan_frame.hpp"
#include "engine/vulkan/vulkan_frame_ring.hpp"
#include "engine/vulkan/vulkan_image.hpp"
#include "engine/vulkan/vulkan_input_layout_cache.hpp"
#include "engine/vulkan/vulkan_instance.hpp"
#include "engine/vulkan/vulkan_memory_allocator.hpp"
#include "engine/vulkan/vulkan_physical_device.hpp"
#include "engine/vulkan/vulkan_pipeline_cache.hpp"
#include "engine/vulkan/vulkan_platform.hpp"
#include "engine/vulkan/vulkan_present_pass.hpp"
#include "engine/vulkan/vulkan_query_pool.hpp"
#include "engine/vulkan/vulkan_queue.hpp"
#include "engine/vulkan/vulkan_renderer_context.hpp"
#include "engine/vulkan/vulkan_sampler_cache.hpp"
#include "engine/vulkan/vulkan_surface.hpp"
#include "engine/vulkan/vulkan_swapchain.hpp"
#include "engine/vulkan/vulkan_uploader.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace engine::vulkan {

struct VulkanRenderer : Renderer {
    static constexpr std::size_t MAX_FRAMES_IN_FLIGHT = 3;

    static VulkanRenderer*& instance();
    static RendererProbe probe(VulkanPlatform const& platform);

    explicit VulkanRenderer(std::unique_ptr<VulkanPlatform> vulkan_platform);
    ~VulkanRenderer() override;

    RendererContext* get_context(bool* needs_lock) const override;
    bool is_software_renderer() override;
    bool init(RendererFeatures const* features, VirtualRealityDevice* display) override;
    void deinit() override;
    void resize_back_buffer(BackBufferSize const* size, std::int32_t resize_type) override;
    void get_vector(RendererVector type, float* value) const override;
    void get_integer(RendererInteger type, std::int32_t* value) const override;
    bool get_boolean(RendererBoolean type) const override;
    void get_name(RendererName type, std::string* name) const override;
    FrameLatencyMode set_frame_latency_mode(FrameLatencyMode mode) override;
    void invalidate_render_state_cache() override;
    void create_shader_pipelines(JobState& job) override;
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
    void log_frame_statistics() override;

    bool can_create_window() const;
    VkInstance instance_handle() const;
    bool create_swapchain(VkSurfaceKHR surface_handle, BackBufferSize const* window_size, bool vertical_sync_requested, bool depth_buffer);
    void finish_window_creation(BackBufferSize const* window_size);
    void release_swapchain();
    void present_frame(std::vector<void (*)()> const& before_hooks, std::vector<void (*)()> const& after_hooks);
    void set_vertical_sync(bool enabled);
    VkDevice device_handle() const;
    VmaAllocator allocator_handle() const;
    VkPhysicalDeviceProperties const& physical_device_properties() const;
    bool negative_one_to_one_depth() const;
    VkSampleCountFlagBits multisample_count(std::uint8_t* mode) const;
    VulkanDefaultFrameBuffer* default_frame_buffer();
    VkCommandBuffer current_commands();
    VkCommandBuffer update_commands(VulkanImage const& image, VkImageLayout settled_layout);
    VkCommandBuffer upload_commands();
    std::uint64_t pending_completion_value() const;
    std::uint64_t completed_value() const;
    bool is_complete(std::uint64_t value) const;
    void wait_for_completion(std::uint64_t value);
    void flush_commands();

    mutable VulkanRendererContext context;
    bool window_created = false;
    bool vertical_sync = false;

private:
    bool create_device_objects();
    bool recreate_swapchain();
    bool begin_frame();
    void end_frame();
    void present_on_worker(VolkDeviceTable const& table, std::size_t frame_slot, VkCommandBuffer commands, VkCommandBuffer upload_commands,
                           std::uint64_t completion_value);
    bool start_recording();
    std::size_t frames_in_flight() const;
    void enumerate_multisample_modes();

    std::unique_ptr<VulkanPlatform> platform;
    std::optional<VulkanInstance> vulkan_instance;
    std::optional<VulkanPhysicalDevice> physical_device;
    std::optional<VulkanDevice> device;
    std::optional<VulkanMemoryAllocator> memory_allocator;
    VulkanDeviceObject<VkSemaphore> frame_timeline;
    VulkanCommandPoolResetter command_pool_resetter;
    std::vector<VulkanFrame> frames;
    std::optional<VulkanPresentPass> present_pass;
    VulkanSurface surface;
    std::optional<VulkanSwapchain> swapchain;
    std::optional<VulkanDefaultFrameBuffer> window_image;
    std::uint64_t submitted_frame_count = 0;
    std::size_t frame_index = 0;
    bool recording = false;
    bool present_active = false;
    bool swapchain_outdated = false;
    bool window_depth_buffer = false;
    std::uint64_t presented_frame_count = 0;
    BackBufferSize requested_back_buffer_size;
    std::int32_t requested_resize_type = 0;

public:
    VulkanQueue queue;
    VulkanDeletionQueue deletion_queue;
    VulkanUploader uploader;
    VulkanFormatTable format_table;
    VulkanSamplerCache sampler_cache;
    VulkanQueryPool occlusion_query_pool;
    VulkanQueryPool timestamp_query_pool;
    VulkanPipelineCache pipeline_cache;
    VulkanInputLayoutCache input_layout_cache;
    VulkanFrameRing frame_ring;
    VulkanFallbackTextures fallback_textures;
    std::vector<VkSampleCountFlagBits> multisample_modes;
    VulkanCommandStream command_stream;
};

}
