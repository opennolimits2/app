#pragma once

#include "engine/render_program.hpp"
#include "engine/renderer_context.hpp"
#include "engine/vulkan/vulkan.hpp"
#include "engine/vulkan/vulkan_attachment.hpp"
#include "engine/vulkan/vulkan_draw_state.hpp"
#include "engine/vulkan/vulkan_pipeline_key.hpp"
#include "engine/vulkan/vulkan_sampler_parameters.hpp"
#include "engine/vulkan/vulkan_texture_kind.hpp"
#include "engine/vulkan/vulkan_uniform_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

namespace engine {
struct GameObject;
struct RenderQueue;
struct VertexBufferBindSetup;
}

namespace engine::vulkan {

struct VulkanDynamicDraw;
struct VulkanFrameBuffer;
struct VulkanOcclusionQuery;
struct VulkanRenderProgram;
struct VulkanTexture;

struct VulkanRendererContext : RendererContext {
    struct PendingClear {
        std::optional<VkClearColorValue> color;
        bool depth = false;
        bool stencil = false;
        std::uint32_t stencil_value = 0;

        bool any() const;
    };

    struct RenderTarget {
        std::array<VulkanAttachment, 5> colors = {};
        VulkanAttachment depth_stencil;
        VkExtent2D extent = {};

        bool valid() const;
        bool has_color() const;
        bool has_stencil() const;
    };

    std::recursive_mutex mutex;
    mutable VulkanDrawState draw_state;
    mutable VulkanOcclusionQuery* open_query = nullptr;

    bool get_boolean(RendererContextBoolean type) const override;
    void set_boolean(RendererContextBoolean type, bool value) const override;
    void set_depth_range(float near_depth, float far_depth) const override;
    void set_culling(bool enabled) const override;
    void set_front_face_clockwise(bool clockwise) const override;
    void set_polygon_offset(bool enabled, float factor, float units) const override;
    void set_texture_lod_bias(float bias) const override;
    void set_texture_filtering(std::int32_t level) const override;
    std::uint64_t render(Shader const* shader, ShaderSetupPass const* pass) const override;
    void present_to_head_mounted_display(FrameBuffer* frame_buffer, MirrorMode mode, std::int32_t view_index, std::int32_t view_count,
                                         gui::Rect const& viewport) override;
    void clear(ClearBuffer const* buffers, std::uint32_t color, std::int32_t stencil) override;
    void set_viewport(ViewportRectangle const* rectangle) const override;
    void set_render_target(FrameBuffer* target, ViewportRectangle const* rectangle, RenderTargetClear const* clear_buffers) override;
    FrameBuffer* get_render_target() const override;
    void copy_frame_buffer_to_texture(FrameBuffer const* source, ViewportRectangle const* rectangle, std::int32_t x_offset, std::int32_t y_offset,
                                      Texture const* texture, std::int32_t level, std::uint32_t cube_face) const override;
    void blit(FrameBuffer* source, FrameBuffer* target, std::array<std::int32_t, 2> const* position, std::array<std::int32_t, 2> const* size,
              std::array<std::int32_t, 2> const* destination) override;
    void finish_frame() const override;
    void flush_commands() override;
    void lock() override;
    void unlock() override;

    bool begin_rendering() const;
    void end_rendering() const;
    void finish_rendering() const;
    bool is_rendering() const;
    VkCommandBuffer commands() const;
    void prepare_texture_for_sampling(VulkanTexture const& texture) const;
    void release_frame_buffer(VulkanFrameBuffer const* frame_buffer);
    void window_image_changed();
    void draw_dynamic_primitives(VulkanDynamicDraw& dynamic_draw);
    void reset_bindings() const;
    RenderTarget current_render_target() const;

private:
    static constexpr std::size_t TEXTURE_UNIT_COUNT = 16;
    static constexpr std::uint64_t INSTANCES_PER_BATCH = 0x2aa;
    static constexpr std::uint64_t GENERATED_INDEX_COUNT = 0xffff;
    static constexpr VkDeviceSize GENERATED_INDEX_BYTES = 0x20000;

    struct TextureUnit {
        VulkanTexture const* texture = nullptr;
        bool own_sampler = true;
    };

    struct ResolvedTextureUnit {
        std::uint32_t texture_identifier = 0;
        VulkanTextureKind kind = VulkanTextureKind::none;
        VulkanSamplerParameters parameters;
        VkDescriptorImageInfo image = {};
    };

    struct PassState {
        bool depth_writes = true;
        bool culling = true;
        bool polygon_offset = false;
        std::optional<StencilCommand> stencil;
    };

    struct DepthStencilState {
        bool depth_write = true;
        VkCompareOp depth_compare = VK_COMPARE_OP_LESS_OR_EQUAL;
        bool stencil = false;
        VkCompareOp stencil_compare = VK_COMPARE_OP_ALWAYS;
        VkStencilOp fail = VK_STENCIL_OP_KEEP;
        VkStencilOp depth_fail = VK_STENCIL_OP_KEEP;
        VkStencilOp pass = VK_STENCIL_OP_KEEP;
        std::uint32_t compare_mask = 0xff;
        std::uint32_t reference = 0;

        bool operator==(DepthStencilState const&) const = default;
    };

    struct VertexSource {
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceSize offset = 0;
        VkDeviceSize stride = 0;

        bool operator==(VertexSource const&) const = default;
    };

    struct GeneratedIndices {
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceSize offset = 0;
        std::uint64_t frame_serial = 0;
    };

    struct BoundState {
        VkCommandBuffer commands = VK_NULL_HANDLE;
        VkPipeline pipeline = VK_NULL_HANDLE;
        std::optional<VulkanPipelineKey> pipeline_key;
        VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_MAX_ENUM;
        std::optional<DepthStencilState> depth_stencil;
        std::array<VertexSource, 2> vertex_sources = {};
        VkBuffer index_buffer = VK_NULL_HANDLE;
        VkDeviceSize index_offset = 0;
        VkDescriptorSet uniform_set = VK_NULL_HANDLE;
        std::array<std::uint32_t, VulkanUniformState::BLOCK_COUNT> uniform_offsets = {};
        std::array<VkDescriptorImageInfo, TEXTURE_UNIT_COUNT> images = {};
        std::uint32_t image_mask = 0;
    };

    template <typename Command>
    void apply_pass_command(Command const&) const {
    }
    void apply_pass_command(DisableDepthWritesCommand const& command) const;
    void apply_pass_command(StencilCommand const& command) const;
    void apply_pass_command(PolygonOffsetCommand const& command) const;
    void apply_pass_command(DisableCullingCommand const& command) const;
    void apply_pass_command(LightCommand const& command) const;
    void apply_pass_command(SunLightCommand const& command) const;
    void apply_pass_command(TextureCommand const& command) const;
    void apply_pass_command(TextureSlotCommand const& command) const;
    void apply_queue_commands(std::vector<QueueCommand> const& commands, RenderQueue const* queue, GameObject const* object) const;
    void apply_queue_command(EntityParametersCommand const& command, RenderQueue const* queue, GameObject const* object) const;
    void apply_queue_command(FadeCommand const& command, RenderQueue const* queue, GameObject const* object) const;
    void apply_queue_command(EntityTextureCommand const& command, RenderQueue const* queue, GameObject const* object) const;
    void apply_queue_command(AnimatedTextureCommand const& command, RenderQueue const* queue, GameObject const* object) const;
    void apply_queue_command(EntityVideoTextureCommand const& command, RenderQueue const* queue, GameObject const* object) const;
    void apply_queue_command(ObjectTextureCommand const& command, RenderQueue const* queue, GameObject const* object) const;
    void bind_texture(std::uint32_t unit, Texture const* texture, bool with_sampler) const;
    void apply_pass_render_state() const;
    void apply_polygon_offset_state(bool enabled, float factor, float units) const;
    void build_pipeline_key() const;
    void build_pass_depth_stencil() const;
    void write_object_constants(GameObject const* object) const;
    VkDescriptorImageInfo texture_image(std::uint32_t unit, VulkanTextureKind kind) const;
    void resolve_texture_images() const;
    void prepare_resolved_textures() const;
    void forget_resolved_textures() const;
    void synchronize_command_buffer(VkCommandBuffer recording) const;
    bool begin_draw(VkPrimitiveTopology topology, std::uint32_t input_layout) const;
    void bind_vertex_sources(VkCommandBuffer recording) const;
    void bind_index_buffer(VkBuffer buffer, VkDeviceSize offset) const;
    void draw_indexed(std::uint32_t count, std::uint32_t first, std::int32_t base_vertex) const;
    std::uint64_t draw_render_queue(RenderQueue const* queue) const;
    std::uint64_t draw_index_lists(RenderQueue const* queue, std::int32_t base_vertex) const;
    std::uint64_t draw_generated_indices(RenderQueue const* queue, std::int32_t base_vertex) const;
    std::uint64_t draw_index_ranges(RenderQueue const* queue, std::int32_t base_vertex) const;
    std::uint64_t draw_strips(RenderQueue const* queue, std::int32_t base_vertex) const;
    std::uint64_t draw_moveable_queues(Shader const* shader, ShaderSetupPass const* pass) const;
    std::uint64_t draw_instanced_queues(Shader const* shader, ShaderSetupPass const* pass) const;
    std::uint64_t draw_dynamic(VulkanDynamicDraw& dynamic_draw, std::shared_ptr<VertexBufferBindSetup> const& bind_setup) const;
    static VulkanTopologyClass topology_class(VkPrimitiveTopology topology);

    struct TransferImage {
        VulkanImage* image = nullptr;
        VkFormat format = VK_FORMAT_UNDEFINED;
        VkExtent2D extent = {};
        VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    };

    std::optional<TransferImage> color_transfer_image(FrameBuffer const* frame_buffer) const;
    void copy_region(TransferImage const& source, std::int32_t source_x, std::int32_t source_y, TransferImage const& destination,
                     std::uint32_t destination_level, std::uint32_t destination_layer, std::int32_t destination_x, std::int32_t destination_y,
                     std::int32_t width, std::int32_t height) const;
    void apply_viewport_state() const;
    void apply_rasterizer_state() const;
    void clear_active(RenderTarget const& render_target, std::optional<VkClearColorValue> color, bool depth, bool stencil, std::uint32_t stencil_value) const;

    VulkanFrameBuffer* target = nullptr;
    mutable PendingClear pending_clear;
    mutable bool rendering = false;
    mutable VkCommandBuffer rendering_commands = VK_NULL_HANDLE;
    mutable VulkanRenderProgram const* current_program = nullptr;
    mutable bool instanced_drawing = false;
    mutable std::uint32_t instance_count = 0;
    mutable VertexSource vertex_source;
    mutable VertexSource instance_source;
    mutable std::array<TextureUnit, TEXTURE_UNIT_COUNT> texture_units = {};
    mutable std::array<ResolvedTextureUnit, TEXTURE_UNIT_COUNT> resolved_units = {};
    mutable std::array<VkDescriptorImageInfo, TEXTURE_UNIT_COUNT> unit_images = {};
    mutable std::uint32_t unit_image_mask = 0;
    mutable std::array<VulkanTexture const*, TEXTURE_UNIT_COUNT> sampled_textures = {};
    mutable std::size_t sampled_texture_count = 0;
    mutable bool texture_units_changed = true;
    mutable bool unit_images_pending = true;
    mutable bool pipeline_key_changed = true;
    mutable bool depth_stencil_pending = true;
    mutable DepthStencilState pass_depth_stencil;
    mutable PassState pass_state;
    mutable bool pass_polygon_offset = false;
    mutable VulkanPipelineKey pipeline_key;
    mutable VulkanUniformState uniform_state;
    mutable BoundState bound;
    mutable GeneratedIndices generated_indices;
};

}
