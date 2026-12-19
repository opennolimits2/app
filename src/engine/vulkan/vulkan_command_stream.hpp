#pragma once

#include "engine/vulkan/vulkan.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <span>
#include <thread>
#include <type_traits>

namespace engine::vulkan {

struct VulkanQueue;

struct VulkanCommandStream {
    enum class Operation : std::uint16_t {
        skip,
        command_buffer,
        task,
        begin_command_buffer,
        end_command_buffer,
        begin_rendering,
        end_rendering,
        clear_color_image,
        clear_depth_stencil_image,
        clear_attachments,
        set_viewport,
        set_scissor,
        set_cull_mode,
        set_front_face,
        set_depth_bias_enable,
        set_depth_bias,
        blit_image,
        resolve_image,
        copy_image,
        bind_pipeline,
        set_primitive_topology,
        set_depth_test_enable,
        set_depth_write_enable,
        set_depth_compare_operation,
        set_stencil_test_enable,
        set_stencil_operation,
        set_stencil_compare_mask,
        set_stencil_write_mask,
        set_stencil_reference,
        bind_descriptor_sets,
        push_descriptor_set,
        bind_vertex_buffers,
        bind_index_buffer,
        draw_indexed,
        draw,
        copy_buffer,
        copy_buffer_to_image,
        copy_image_to_buffer,
        pipeline_barrier,
        begin_query,
        end_query,
        write_timestamp,
        push_constants,
        count,
    };

    VulkanCommandStream() = default;
    VulkanCommandStream(VulkanCommandStream const&) = delete;
    VulkanCommandStream& operator=(VulkanCommandStream const&) = delete;
    ~VulkanCommandStream();

    void start(VkDevice owning_device);
    void stop();
    void submit(VulkanQueue& queue, std::span<VkCommandBufferSubmitInfo const> command_buffers, std::span<VkSemaphoreSubmitInfo const> waits,
                std::span<VkSemaphoreSubmitInfo const> signals);
    void publish();
    void drain();
    void begin_frame_arena();
    void mark_swapchain_outdated();
    bool take_swapchain_outdated();
    void count_frame();
    void count_render_call();
    void log_statistics();

    template <typename Task>
    void append_task(Task const& task) {
        static_assert(std::is_trivially_copyable_v<Task> && std::is_trivially_destructible_v<Task> && alignof(Task) <= RECORD_ALIGNMENT);
        auto* const extra = write(Operation::task, VK_NULL_HANDLE, &execute_task<Task>, sizeof(Task));
        std::memcpy(extra, &task, sizeof(Task));
    }

private:
    static constexpr std::uint32_t BATCH_RECORDS = 512;
    static constexpr std::size_t HEADER_BYTES = 4;
    static constexpr std::size_t RECORD_ALIGNMENT = 8;
    static constexpr std::size_t ARENA_BYTES = std::size_t{1} << 20;
    static constexpr std::size_t RING_BYTES = ARENA_BYTES * 2;
    static constexpr auto OPERATION_COUNT = static_cast<std::size_t>(Operation::count);

    using TaskExecution = void (*)(VolkDeviceTable const& table, std::byte const* task);

    struct RecordHeader {
        Operation operation = Operation::skip;
        std::uint16_t size_words = 0;
    };

    struct Statistics {
        std::uint64_t frames = 0;
        std::uint64_t render_calls = 0;
        std::uint64_t batches = 0;
        std::uint64_t drains = 0;
        std::uint64_t ring_stalls = 0;
        std::uint64_t worker_waits = 0;
        std::uint64_t main_cpu_nanoseconds = 0;
        std::uint64_t worker_cpu_nanoseconds = 0;
        std::array<std::uint64_t, OPERATION_COUNT> operations = {};
        std::chrono::steady_clock::time_point time;
    };

    static inline VulkanCommandStream* recording_stream = nullptr;

    template <typename Task>
    static void execute_task(VolkDeviceTable const& table, std::byte const* task) {
        alignas(Task) std::byte storage[sizeof(Task)];
        std::memcpy(storage, task, sizeof(Task));
        (*std::launder(reinterpret_cast<Task const*>(storage)))(table);
    }

    static constexpr std::size_t aligned(std::size_t bytes) {
        return (bytes + RECORD_ALIGNMENT - 1) & ~(RECORD_ALIGNMENT - 1);
    }

    template <typename Value>
    static std::size_t placed_bytes(Value const* source, std::size_t count) {
        return source == nullptr ? 0 : aligned(sizeof(Value) * count);
    }

    template <typename Value>
    static Value* place(std::byte*& cursor, Value const* source, std::size_t count) {
        if (source == nullptr || count == 0) {
            return nullptr;
        }
        auto* const destination = cursor;
        std::memcpy(destination, source, sizeof(Value) * count);
        cursor += aligned(sizeof(Value) * count);
        return reinterpret_cast<Value*>(destination);
    }

    template <typename Payload>
    static Payload read(std::byte const* record) {
        Payload payload;
        std::memcpy(&payload, record + HEADER_BYTES, sizeof(Payload));
        return payload;
    }

    template <typename Payload>
    static std::byte const* extra_of(std::byte const* record) {
        return record + aligned(HEADER_BYTES + sizeof(Payload));
    }

    template <typename Payload>
    std::byte* write(Operation operation, VkCommandBuffer command_buffer, Payload const& payload, std::size_t extra_bytes) {
        if (unpublished_records >= BATCH_RECORDS) {
            publish();
        }
        if (command_buffer != VK_NULL_HANDLE && command_buffer != recorded_command_buffer) {
            recorded_command_buffer = command_buffer;
            auto* const switch_record = reserve(aligned(HEADER_BYTES + sizeof(VkCommandBuffer)));
            RecordHeader const switch_header = {.operation = Operation::command_buffer,
                                                .size_words = static_cast<std::uint16_t>(aligned(HEADER_BYTES + sizeof(VkCommandBuffer)) / 4)};
            std::memcpy(switch_record, &switch_header, sizeof(switch_header));
            std::memcpy(switch_record + HEADER_BYTES, &command_buffer, sizeof(command_buffer));
            ++operation_counts[static_cast<std::size_t>(Operation::command_buffer)];
        }
        auto const extra_offset = aligned(HEADER_BYTES + sizeof(Payload));
        auto const record_bytes = aligned(extra_offset + extra_bytes);
        auto* const record = reserve(record_bytes);
        RecordHeader const header = {.operation = operation, .size_words = static_cast<std::uint16_t>(record_bytes / 4)};
        std::memcpy(record, &header, sizeof(header));
        std::memcpy(record + HEADER_BYTES, &payload, sizeof(Payload));
        ++operation_counts[static_cast<std::size_t>(operation)];
        ++unpublished_records;
        return record + extra_offset;
    }

    static std::uint64_t thread_cpu_nanoseconds(std::thread::native_handle_type thread);
    void capture_main_thread();
    void release_main_thread();
    static char const* operation_name(Operation operation);
    std::byte* reserve(std::size_t bytes);
    void wait_for_space(std::size_t bytes);
    void skip_to_next_arena();
    void run();
    void execute(std::byte const* record, VkCommandBuffer& commands) const;
    void install_recorders();
    Statistics snapshot();

    static VKAPI_ATTR VkResult VKAPI_CALL record_begin_command_buffer(VkCommandBuffer command_buffer, VkCommandBufferBeginInfo const* begin_info);
    static VKAPI_ATTR VkResult VKAPI_CALL record_end_command_buffer(VkCommandBuffer command_buffer);
    static VKAPI_ATTR void VKAPI_CALL record_begin_rendering(VkCommandBuffer command_buffer, VkRenderingInfo const* rendering_info);
    static VKAPI_ATTR void VKAPI_CALL record_end_rendering(VkCommandBuffer command_buffer);
    static VKAPI_ATTR void VKAPI_CALL record_clear_color_image(VkCommandBuffer command_buffer, VkImage image, VkImageLayout layout, VkClearColorValue const* color,
                                                               std::uint32_t range_count, VkImageSubresourceRange const* ranges);
    static VKAPI_ATTR void VKAPI_CALL record_clear_depth_stencil_image(VkCommandBuffer command_buffer, VkImage image, VkImageLayout layout,
                                                                       VkClearDepthStencilValue const* depth_stencil, std::uint32_t range_count,
                                                                       VkImageSubresourceRange const* ranges);
    static VKAPI_ATTR void VKAPI_CALL record_clear_attachments(VkCommandBuffer command_buffer, std::uint32_t attachment_count, VkClearAttachment const* attachments,
                                                               std::uint32_t rectangle_count, VkClearRect const* rectangles);
    static VKAPI_ATTR void VKAPI_CALL record_set_viewport(VkCommandBuffer command_buffer, std::uint32_t first_viewport, std::uint32_t viewport_count,
                                                          VkViewport const* viewports);
    static VKAPI_ATTR void VKAPI_CALL record_set_scissor(VkCommandBuffer command_buffer, std::uint32_t first_scissor, std::uint32_t scissor_count,
                                                         VkRect2D const* scissors);
    static VKAPI_ATTR void VKAPI_CALL record_set_cull_mode(VkCommandBuffer command_buffer, VkCullModeFlags cull_mode);
    static VKAPI_ATTR void VKAPI_CALL record_set_front_face(VkCommandBuffer command_buffer, VkFrontFace front_face);
    static VKAPI_ATTR void VKAPI_CALL record_set_depth_bias_enable(VkCommandBuffer command_buffer, VkBool32 enabled);
    static VKAPI_ATTR void VKAPI_CALL record_set_depth_bias(VkCommandBuffer command_buffer, float constant_factor, float clamp, float slope_factor);
    static VKAPI_ATTR void VKAPI_CALL record_blit_image(VkCommandBuffer command_buffer, VkImage source, VkImageLayout source_layout, VkImage destination,
                                                        VkImageLayout destination_layout, std::uint32_t region_count, VkImageBlit const* regions, VkFilter filter);
    static VKAPI_ATTR void VKAPI_CALL record_resolve_image(VkCommandBuffer command_buffer, VkImage source, VkImageLayout source_layout, VkImage destination,
                                                           VkImageLayout destination_layout, std::uint32_t region_count, VkImageResolve const* regions);
    static VKAPI_ATTR void VKAPI_CALL record_copy_image(VkCommandBuffer command_buffer, VkImage source, VkImageLayout source_layout, VkImage destination,
                                                        VkImageLayout destination_layout, std::uint32_t region_count, VkImageCopy const* regions);
    static VKAPI_ATTR void VKAPI_CALL record_bind_pipeline(VkCommandBuffer command_buffer, VkPipelineBindPoint bind_point, VkPipeline pipeline);
    static VKAPI_ATTR void VKAPI_CALL record_set_primitive_topology(VkCommandBuffer command_buffer, VkPrimitiveTopology topology);
    static VKAPI_ATTR void VKAPI_CALL record_set_depth_test_enable(VkCommandBuffer command_buffer, VkBool32 enabled);
    static VKAPI_ATTR void VKAPI_CALL record_set_depth_write_enable(VkCommandBuffer command_buffer, VkBool32 enabled);
    static VKAPI_ATTR void VKAPI_CALL record_set_depth_compare_operation(VkCommandBuffer command_buffer, VkCompareOp operation);
    static VKAPI_ATTR void VKAPI_CALL record_set_stencil_test_enable(VkCommandBuffer command_buffer, VkBool32 enabled);
    static VKAPI_ATTR void VKAPI_CALL record_set_stencil_operation(VkCommandBuffer command_buffer, VkStencilFaceFlags faces, VkStencilOp fail_operation,
                                                                   VkStencilOp pass_operation, VkStencilOp depth_fail_operation, VkCompareOp compare_operation);
    static VKAPI_ATTR void VKAPI_CALL record_set_stencil_compare_mask(VkCommandBuffer command_buffer, VkStencilFaceFlags faces, std::uint32_t mask);
    static VKAPI_ATTR void VKAPI_CALL record_set_stencil_write_mask(VkCommandBuffer command_buffer, VkStencilFaceFlags faces, std::uint32_t mask);
    static VKAPI_ATTR void VKAPI_CALL record_set_stencil_reference(VkCommandBuffer command_buffer, VkStencilFaceFlags faces, std::uint32_t reference);
    static VKAPI_ATTR void VKAPI_CALL record_bind_descriptor_sets(VkCommandBuffer command_buffer, VkPipelineBindPoint bind_point, VkPipelineLayout layout,
                                                                  std::uint32_t first_set, std::uint32_t set_count, VkDescriptorSet const* sets,
                                                                  std::uint32_t dynamic_offset_count, std::uint32_t const* dynamic_offsets);
    static VKAPI_ATTR void VKAPI_CALL record_push_descriptor_set(VkCommandBuffer command_buffer, VkPipelineBindPoint bind_point, VkPipelineLayout layout,
                                                                 std::uint32_t set, std::uint32_t write_count, VkWriteDescriptorSet const* writes);
    static VKAPI_ATTR void VKAPI_CALL record_bind_vertex_buffers(VkCommandBuffer command_buffer, std::uint32_t first_binding, std::uint32_t binding_count,
                                                                 VkBuffer const* buffers, VkDeviceSize const* offsets, VkDeviceSize const* sizes,
                                                                 VkDeviceSize const* strides);
    static VKAPI_ATTR void VKAPI_CALL record_bind_index_buffer(VkCommandBuffer command_buffer, VkBuffer buffer, VkDeviceSize offset, VkIndexType index_type);
    static VKAPI_ATTR void VKAPI_CALL record_draw_indexed(VkCommandBuffer command_buffer, std::uint32_t index_count, std::uint32_t instance_count,
                                                          std::uint32_t first_index, std::int32_t vertex_offset, std::uint32_t first_instance);
    static VKAPI_ATTR void VKAPI_CALL record_draw(VkCommandBuffer command_buffer, std::uint32_t vertex_count, std::uint32_t instance_count, std::uint32_t first_vertex,
                                                  std::uint32_t first_instance);
    static VKAPI_ATTR void VKAPI_CALL record_copy_buffer(VkCommandBuffer command_buffer, VkBuffer source, VkBuffer destination, std::uint32_t region_count,
                                                         VkBufferCopy const* regions);
    static VKAPI_ATTR void VKAPI_CALL record_copy_buffer_to_image(VkCommandBuffer command_buffer, VkBuffer source, VkImage destination,
                                                                  VkImageLayout destination_layout, std::uint32_t region_count, VkBufferImageCopy const* regions);
    static VKAPI_ATTR void VKAPI_CALL record_copy_image_to_buffer(VkCommandBuffer command_buffer, VkImage source, VkImageLayout source_layout,
                                                                  VkBuffer destination, std::uint32_t region_count, VkBufferImageCopy const* regions);
    static VKAPI_ATTR void VKAPI_CALL record_pipeline_barrier(VkCommandBuffer command_buffer, VkDependencyInfo const* dependency);
    static VKAPI_ATTR void VKAPI_CALL record_begin_query(VkCommandBuffer command_buffer, VkQueryPool pool, std::uint32_t query, VkQueryControlFlags flags);
    static VKAPI_ATTR void VKAPI_CALL record_end_query(VkCommandBuffer command_buffer, VkQueryPool pool, std::uint32_t query);
    static VKAPI_ATTR void VKAPI_CALL record_write_timestamp(VkCommandBuffer command_buffer, VkPipelineStageFlags2 stage, VkQueryPool pool, std::uint32_t query);
    static VKAPI_ATTR void VKAPI_CALL record_push_constants(VkCommandBuffer command_buffer, VkPipelineLayout layout, VkShaderStageFlags stages, std::uint32_t offset,
                                                            std::uint32_t size, void const* values);

    alignas(64) VolkDeviceTable table = {};
    VkDevice device = VK_NULL_HANDLE;
    std::unique_ptr<std::byte[]> ring;
    std::thread::native_handle_type main_thread = {};
    Statistics restarted;

    alignas(64) std::uint64_t write_position = 0;
    std::uint64_t published_position = 0;
    std::uint64_t consumed_position_seen = 0;
    std::uint32_t unpublished_records = 0;
    VkCommandBuffer recorded_command_buffer = VK_NULL_HANDLE;
    std::uint64_t batch_count = 0;
    std::uint64_t drain_count = 0;
    std::uint64_t ring_stall_count = 0;
    std::uint64_t frame_count = 0;
    std::uint64_t render_call_count = 0;
    std::array<std::uint64_t, OPERATION_COUNT> operation_counts = {};

    alignas(64) std::atomic<std::uint64_t> published{0};
    alignas(64) std::atomic<std::uint64_t> consumed{0};
    alignas(64) std::atomic<std::uint64_t> worker_wait_count{0};
    bool worker_running = false;
    std::atomic<bool> swapchain_outdated{false};
    alignas(64) std::thread worker;
};

}
