#include "engine/vulkan/vulkan_command_stream.hpp"

#include "engine/log_function.hpp"
#include "engine/vulkan/vulkan_queue.hpp"
#include "engine/vulkan/vulkan_result.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

#if defined(__APPLE__)
#include <mach/mach.h>
#include <pthread.h>
#elif defined(__linux__)
#include <pthread.h>
#include <time.h>
#elif defined(_WIN32)
#include <windows.h>
#endif

namespace engine::vulkan {

namespace {

#pragma pack(push, 4)

struct EmptyPayload {};

struct FlagsPayload {
    std::uint32_t value = 0;
};

struct ClearColorPayload {
    VkImage image = VK_NULL_HANDLE;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
    std::uint32_t range_count = 0;
    VkClearColorValue color = {};
};

struct ClearDepthStencilPayload {
    VkImage image = VK_NULL_HANDLE;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
    std::uint32_t range_count = 0;
    VkClearDepthStencilValue depth_stencil = {};
};

struct ClearAttachmentsPayload {
    std::uint32_t attachment_count = 0;
    std::uint32_t rectangle_count = 0;
};

struct RangePayload {
    std::uint32_t first = 0;
    std::uint32_t count = 0;
};

struct DepthBiasPayload {
    float constant_factor = 0.0f;
    float clamp = 0.0f;
    float slope_factor = 0.0f;
};

struct ImageTransferPayload {
    VkImage source = VK_NULL_HANDLE;
    VkImage destination = VK_NULL_HANDLE;
    VkImageLayout source_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    VkImageLayout destination_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    std::uint32_t region_count = 0;
    VkFilter filter = VK_FILTER_NEAREST;
};

struct BindPipelinePayload {
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkPipelineBindPoint bind_point = VK_PIPELINE_BIND_POINT_GRAPHICS;
};

struct StencilOperationPayload {
    VkStencilFaceFlags faces = 0;
    VkStencilOp fail_operation = VK_STENCIL_OP_KEEP;
    VkStencilOp pass_operation = VK_STENCIL_OP_KEEP;
    VkStencilOp depth_fail_operation = VK_STENCIL_OP_KEEP;
    VkCompareOp compare_operation = VK_COMPARE_OP_ALWAYS;
};

struct StencilValuePayload {
    VkStencilFaceFlags faces = 0;
    std::uint32_t value = 0;
};

struct BindDescriptorSetsPayload {
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipelineBindPoint bind_point = VK_PIPELINE_BIND_POINT_GRAPHICS;
    std::uint32_t first_set = 0;
    std::uint32_t set_count = 0;
    std::uint32_t dynamic_offset_count = 0;
};

struct PushDescriptorSetPayload {
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipelineBindPoint bind_point = VK_PIPELINE_BIND_POINT_GRAPHICS;
    std::uint32_t set = 0;
    std::uint32_t write_count = 0;
    VkWriteDescriptorSet const* writes = nullptr;
};

struct BindVertexBuffersPayload {
    std::uint32_t first_binding = 0;
    std::uint32_t binding_count = 0;
    std::uint32_t has_sizes = 0;
    std::uint32_t has_strides = 0;
};

struct BindIndexBufferPayload {
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceSize offset = 0;
    VkIndexType index_type = VK_INDEX_TYPE_UINT16;
};

struct DrawIndexedPayload {
    std::uint32_t index_count = 0;
    std::uint32_t instance_count = 0;
    std::uint32_t first_index = 0;
    std::int32_t vertex_offset = 0;
    std::uint32_t first_instance = 0;
};

struct DrawPayload {
    std::uint32_t vertex_count = 0;
    std::uint32_t instance_count = 0;
    std::uint32_t first_vertex = 0;
    std::uint32_t first_instance = 0;
};

struct CopyBufferPayload {
    VkBuffer source = VK_NULL_HANDLE;
    VkBuffer destination = VK_NULL_HANDLE;
    std::uint32_t region_count = 0;
};

struct BufferImageCopyPayload {
    VkBuffer buffer = VK_NULL_HANDLE;
    VkImage image = VK_NULL_HANDLE;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
    std::uint32_t region_count = 0;
};

struct QueryPayload {
    VkQueryPool pool = VK_NULL_HANDLE;
    VkPipelineStageFlags2 stage = 0;
    std::uint32_t query = 0;
    VkQueryControlFlags flags = 0;
};

struct PushConstantsPayload {
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkShaderStageFlags stages = 0;
    std::uint32_t offset = 0;
    std::uint32_t size = 0;
};

#pragma pack(pop)

}

VulkanCommandStream::~VulkanCommandStream() {
    stop();
}

void VulkanCommandStream::start(VkDevice owning_device) {
    stop();
    device = owning_device;
    volkLoadDeviceTable(&table, device);
    capture_main_thread();
    frame_count = 0;
    ring = std::make_unique<std::byte[]>(RING_BYTES);
    write_position = 0;
    published_position = 0;
    consumed_position_seen = 0;
    unpublished_records = 0;
    recorded_command_buffer = VK_NULL_HANDLE;
    published.store(0, std::memory_order_relaxed);
    consumed.store(0, std::memory_order_relaxed);
    swapchain_outdated.store(false, std::memory_order_relaxed);
    recording_stream = this;
    install_recorders();
    worker_running = true;
    worker = std::thread([this] { run(); });
    restarted = snapshot();
}

void VulkanCommandStream::stop() {
    if (device == VK_NULL_HANDLE) {
        return;
    }
    log_statistics();
    if (worker.joinable()) {
        append_task([stream = this](VolkDeviceTable const&) { stream->worker_running = false; });
        publish();
        worker.join();
        recording_stream = nullptr;
        volkLoadDevice(device);
        ring.reset();
    }
    release_main_thread();
    device = VK_NULL_HANDLE;
}

void VulkanCommandStream::submit(VulkanQueue& queue, std::span<VkCommandBufferSubmitInfo const> command_buffers, std::span<VkSemaphoreSubmitInfo const> waits,
                                 std::span<VkSemaphoreSubmitInfo const> signals) {
    std::array<VkCommandBufferSubmitInfo, 2> buffer_copies = {};
    std::array<VkSemaphoreSubmitInfo, 2> wait_copies = {};
    std::array<VkSemaphoreSubmitInfo, 2> signal_copies = {};
    std::copy_n(command_buffers.begin(), std::min(command_buffers.size(), buffer_copies.size()), buffer_copies.begin());
    std::copy_n(waits.begin(), std::min(waits.size(), wait_copies.size()), wait_copies.begin());
    std::copy_n(signals.begin(), std::min(signals.size(), signal_copies.size()), signal_copies.begin());
    append_task([target = &queue, buffer_copies, buffer_count = static_cast<std::uint32_t>(command_buffers.size()), wait_copies,
                 wait_count = static_cast<std::uint32_t>(waits.size()), signal_copies,
                 signal_count = static_cast<std::uint32_t>(signals.size())](VolkDeviceTable const&) {
        VkSubmitInfo2 const submission = {
            .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
            .waitSemaphoreInfoCount = wait_count,
            .pWaitSemaphoreInfos = wait_copies.data(),
            .commandBufferInfoCount = buffer_count,
            .pCommandBufferInfos = buffer_copies.data(),
            .signalSemaphoreInfoCount = signal_count,
            .pSignalSemaphoreInfos = signal_copies.data(),
        };
        VulkanResult::succeeded(target->submit(submission, VK_NULL_HANDLE), "vkQueueSubmit2");
    });
    publish();
}

void VulkanCommandStream::publish() {
    if (write_position == published_position) {
        return;
    }
    published_position = write_position;
    unpublished_records = 0;
    ++batch_count;
    published.store(published_position, std::memory_order_release);
    published.notify_one();
}

void VulkanCommandStream::drain() {
    if (!worker.joinable()) {
        return;
    }
    publish();
    auto observed = consumed.load(std::memory_order_acquire);
    if (observed == write_position) {
        return;
    }
    ++drain_count;
    while (observed != write_position) {
        consumed.wait(observed, std::memory_order_acquire);
        observed = consumed.load(std::memory_order_acquire);
    }
    consumed_position_seen = observed;
}

void VulkanCommandStream::begin_frame_arena() {
    if (!worker.joinable() || (write_position & (ARENA_BYTES - 1)) == 0) {
        return;
    }
    skip_to_next_arena();
}

void VulkanCommandStream::mark_swapchain_outdated() {
    swapchain_outdated.store(true, std::memory_order_relaxed);
}

bool VulkanCommandStream::take_swapchain_outdated() {
    if (!swapchain_outdated.load(std::memory_order_relaxed)) {
        return false;
    }
    return swapchain_outdated.exchange(false, std::memory_order_relaxed);
}

void VulkanCommandStream::count_frame() {
    ++frame_count;
}

void VulkanCommandStream::count_render_call() {
    ++render_call_count;
}

std::uint64_t VulkanCommandStream::thread_cpu_nanoseconds(std::thread::native_handle_type thread) {
#if defined(__APPLE__)
    thread_basic_info_data_t information = {};
    mach_msg_type_number_t count = THREAD_BASIC_INFO_COUNT;
    if (thread_info(pthread_mach_thread_np(thread), THREAD_BASIC_INFO, reinterpret_cast<thread_info_t>(&information), &count) != KERN_SUCCESS) {
        return 0;
    }
    auto const seconds = static_cast<std::uint64_t>(information.user_time.seconds) + static_cast<std::uint64_t>(information.system_time.seconds);
    auto const microseconds = static_cast<std::uint64_t>(information.user_time.microseconds) + static_cast<std::uint64_t>(information.system_time.microseconds);
    return seconds * 1000000000ull + microseconds * 1000ull;
#elif defined(__linux__)
    clockid_t clock = {};
    if (pthread_getcpuclockid(thread, &clock) != 0) {
        return 0;
    }
    timespec time = {};
    clock_gettime(clock, &time);
    return static_cast<std::uint64_t>(time.tv_sec) * 1000000000ull + static_cast<std::uint64_t>(time.tv_nsec);
#elif defined(_WIN32)
    FILETIME creation_time = {};
    FILETIME exit_time = {};
    FILETIME kernel = {};
    FILETIME user = {};
    if (thread == nullptr || GetThreadTimes(thread, &creation_time, &exit_time, &kernel, &user) == 0) {
        return 0;
    }
    auto const hundred_nanoseconds = [](FILETIME const& time) {
        return static_cast<std::uint64_t>(time.dwHighDateTime) << 32 | static_cast<std::uint64_t>(time.dwLowDateTime);
    };
    return (hundred_nanoseconds(kernel) + hundred_nanoseconds(user)) * 100ull;
#else
    static_cast<void>(thread);
    return 0;
#endif
}

void VulkanCommandStream::capture_main_thread() {
#if defined(__APPLE__) || defined(__linux__)
    main_thread = pthread_self();
#elif defined(_WIN32)
    release_main_thread();
    HANDLE duplicated = nullptr;
    if (DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &duplicated, THREAD_QUERY_LIMITED_INFORMATION, FALSE, 0) != 0) {
        main_thread = duplicated;
    }
#endif
}

void VulkanCommandStream::release_main_thread() {
#if defined(_WIN32)
    if (main_thread != nullptr) {
        CloseHandle(main_thread);
    }
    main_thread = {};
#endif
}

char const* VulkanCommandStream::operation_name(Operation operation) {
    switch (operation) {
    case Operation::skip:
        return "skip";
    case Operation::command_buffer:
        return "command buffer switch";
    case Operation::task:
        return "task";
    case Operation::begin_command_buffer:
        return "begin command buffer";
    case Operation::end_command_buffer:
        return "end command buffer";
    case Operation::begin_rendering:
        return "begin rendering";
    case Operation::end_rendering:
        return "end rendering";
    case Operation::clear_color_image:
        return "clear color image";
    case Operation::clear_depth_stencil_image:
        return "clear depth stencil image";
    case Operation::clear_attachments:
        return "clear attachments";
    case Operation::set_viewport:
        return "set viewport";
    case Operation::set_scissor:
        return "set scissor";
    case Operation::set_cull_mode:
        return "set cull mode";
    case Operation::set_front_face:
        return "set front face";
    case Operation::set_depth_bias_enable:
        return "set depth bias enable";
    case Operation::set_depth_bias:
        return "set depth bias";
    case Operation::blit_image:
        return "blit image";
    case Operation::resolve_image:
        return "resolve image";
    case Operation::copy_image:
        return "copy image";
    case Operation::bind_pipeline:
        return "bind pipeline";
    case Operation::set_primitive_topology:
        return "set primitive topology";
    case Operation::set_depth_test_enable:
        return "set depth test enable";
    case Operation::set_depth_write_enable:
        return "set depth write enable";
    case Operation::set_depth_compare_operation:
        return "set depth compare";
    case Operation::set_stencil_test_enable:
        return "set stencil test enable";
    case Operation::set_stencil_operation:
        return "set stencil operation";
    case Operation::set_stencil_compare_mask:
        return "set stencil compare mask";
    case Operation::set_stencil_write_mask:
        return "set stencil write mask";
    case Operation::set_stencil_reference:
        return "set stencil reference";
    case Operation::bind_descriptor_sets:
        return "bind descriptor sets";
    case Operation::push_descriptor_set:
        return "push descriptor set";
    case Operation::bind_vertex_buffers:
        return "bind vertex buffers";
    case Operation::bind_index_buffer:
        return "bind index buffer";
    case Operation::draw_indexed:
        return "draw indexed";
    case Operation::draw:
        return "draw";
    case Operation::copy_buffer:
        return "copy buffer";
    case Operation::copy_buffer_to_image:
        return "copy buffer to image";
    case Operation::copy_image_to_buffer:
        return "copy image to buffer";
    case Operation::pipeline_barrier:
        return "barrier";
    case Operation::begin_query:
        return "begin query";
    case Operation::end_query:
        return "end query";
    case Operation::write_timestamp:
        return "write timestamp";
    case Operation::push_constants:
        return "push constants";
    case Operation::count:
        break;
    }
    return "unknown";
}

VulkanCommandStream::Statistics VulkanCommandStream::snapshot() {
    return {
        .frames = frame_count,
        .render_calls = render_call_count,
        .batches = batch_count,
        .drains = drain_count,
        .ring_stalls = ring_stall_count,
        .worker_waits = worker_wait_count.load(std::memory_order_relaxed),
        .main_cpu_nanoseconds = thread_cpu_nanoseconds(main_thread),
        .worker_cpu_nanoseconds = worker.joinable() ? thread_cpu_nanoseconds(worker.native_handle()) : 0,
        .operations = operation_counts,
        .time = std::chrono::steady_clock::now(),
    };
}

void VulkanCommandStream::log_statistics() {
    auto const current = snapshot();
    auto const frames = static_cast<double>(std::max<std::uint64_t>(current.frames - restarted.frames, 1));
    auto const seconds = std::chrono::duration<double>(current.time - restarted.time).count();
    auto const per_frame = [frames](std::uint64_t now, std::uint64_t before) { return static_cast<double>(now - before) / frames; };
    auto commands = std::uint64_t{0};
    std::string histogram;
    for (std::size_t index = 0; index < OPERATION_COUNT; ++index) {
        auto const amount = current.operations[index] - restarted.operations[index];
        if (amount == 0) {
            continue;
        }
        auto const operation = static_cast<Operation>(index);
        if (operation != Operation::command_buffer && operation != Operation::task) {
            commands += amount;
        }
        std::array<char, 96> entry = {};
        std::snprintf(entry.data(), entry.size(), "%s%s %.1f", histogram.empty() ? "" : ", ", operation_name(operation), static_cast<double>(amount) / frames);
        histogram += entry.data();
    }
    log_notice("Vulkan submit thread: %llu frames in %.1f s (%.3f ms/frame), main thread cpu %.3f ms/frame, worker cpu %.3f ms/frame, "
               "%.1f render calls/frame, %.0f commands/frame, %.1f batches/frame, %.3f drains/frame, %.1f worker waits/frame, %llu ring stalls\n",
               static_cast<unsigned long long>(current.frames - restarted.frames), seconds, seconds * 1000.0 / frames,
               per_frame(current.main_cpu_nanoseconds, restarted.main_cpu_nanoseconds) / 1000000.0,
               per_frame(current.worker_cpu_nanoseconds, restarted.worker_cpu_nanoseconds) / 1000000.0, per_frame(current.render_calls, restarted.render_calls),
               static_cast<double>(commands) / frames, per_frame(current.batches, restarted.batches), per_frame(current.drains, restarted.drains),
               per_frame(current.worker_waits, restarted.worker_waits), static_cast<unsigned long long>(current.ring_stalls - restarted.ring_stalls));
    if (!histogram.empty()) {
        log_notice("Vulkan submit thread commands per frame: %s\n", histogram.c_str());
    }
    capture_main_thread();
    restarted = snapshot();
}

std::byte* VulkanCommandStream::reserve(std::size_t bytes) {
    if ((write_position & (ARENA_BYTES - 1)) + bytes > ARENA_BYTES) {
        skip_to_next_arena();
    }
    wait_for_space(bytes);
    auto* const record = ring.get() + (write_position & (RING_BYTES - 1));
    write_position += bytes;
    return record;
}

void VulkanCommandStream::skip_to_next_arena() {
    auto const remaining = ARENA_BYTES - (write_position & (ARENA_BYTES - 1));
    wait_for_space(remaining);
    RecordHeader const header = {.operation = Operation::skip};
    std::memcpy(ring.get() + (write_position & (RING_BYTES - 1)), &header, sizeof(header));
    write_position += remaining;
}

void VulkanCommandStream::wait_for_space(std::size_t bytes) {
    auto const fits = [this, bytes] { return write_position + bytes - consumed_position_seen <= RING_BYTES; };
    if (fits()) {
        return;
    }
    consumed_position_seen = consumed.load(std::memory_order_acquire);
    if (fits()) {
        return;
    }
    publish();
    ++ring_stall_count;
    while (!fits()) {
        consumed.wait(consumed_position_seen, std::memory_order_acquire);
        consumed_position_seen = consumed.load(std::memory_order_acquire);
    }
}

void VulkanCommandStream::run() {
    auto const* const memory = ring.get();
    std::uint64_t position = 0;
    VkCommandBuffer commands = VK_NULL_HANDLE;
    while (worker_running) {
        auto const available = published.load(std::memory_order_acquire);
        if (available == position) {
            worker_wait_count.fetch_add(1, std::memory_order_relaxed);
            published.wait(position, std::memory_order_acquire);
            continue;
        }
        while (position != available) {
            auto const* const record = memory + (position & (RING_BYTES - 1));
            RecordHeader header;
            std::memcpy(&header, record, sizeof(header));
            if (header.operation == Operation::skip) {
                position = (position | (ARENA_BYTES - 1)) + 1;
                continue;
            }
            execute(record, commands);
            position += std::uint64_t{header.size_words} * 4;
        }
        consumed.store(position, std::memory_order_release);
        consumed.notify_all();
    }
}

void VulkanCommandStream::execute(std::byte const* record, VkCommandBuffer& commands) const {
    RecordHeader header;
    std::memcpy(&header, record, sizeof(header));
    switch (header.operation) {
    case Operation::skip:
    case Operation::count:
        return;
    case Operation::command_buffer:
        commands = read<VkCommandBuffer>(record);
        return;
    case Operation::task:
        read<TaskExecution>(record)(table, extra_of<TaskExecution>(record));
        return;
    case Operation::begin_command_buffer: {
        VkCommandBufferBeginInfo const begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = read<FlagsPayload>(record).value};
        VulkanResult::succeeded(table.vkBeginCommandBuffer(commands, &begin), "vkBeginCommandBuffer");
        return;
    }
    case Operation::end_command_buffer:
        VulkanResult::succeeded(table.vkEndCommandBuffer(commands), "vkEndCommandBuffer");
        return;
    case Operation::begin_rendering: {
        auto const information = read<VkRenderingInfo>(record);
        table.vkCmdBeginRendering(commands, &information);
        return;
    }
    case Operation::end_rendering:
        table.vkCmdEndRendering(commands);
        return;
    case Operation::clear_color_image: {
        auto const payload = read<ClearColorPayload>(record);
        table.vkCmdClearColorImage(commands, payload.image, payload.layout, &payload.color, payload.range_count,
                                   reinterpret_cast<VkImageSubresourceRange const*>(extra_of<ClearColorPayload>(record)));
        return;
    }
    case Operation::clear_depth_stencil_image: {
        auto const payload = read<ClearDepthStencilPayload>(record);
        table.vkCmdClearDepthStencilImage(commands, payload.image, payload.layout, &payload.depth_stencil, payload.range_count,
                                          reinterpret_cast<VkImageSubresourceRange const*>(extra_of<ClearDepthStencilPayload>(record)));
        return;
    }
    case Operation::clear_attachments: {
        auto const payload = read<ClearAttachmentsPayload>(record);
        auto const* const attachments = extra_of<ClearAttachmentsPayload>(record);
        auto const* const rectangles = attachments + aligned(sizeof(VkClearAttachment) * payload.attachment_count);
        table.vkCmdClearAttachments(commands, payload.attachment_count, reinterpret_cast<VkClearAttachment const*>(attachments), payload.rectangle_count,
                                    reinterpret_cast<VkClearRect const*>(rectangles));
        return;
    }
    case Operation::set_viewport: {
        auto const payload = read<RangePayload>(record);
        table.vkCmdSetViewport(commands, payload.first, payload.count, reinterpret_cast<VkViewport const*>(extra_of<RangePayload>(record)));
        return;
    }
    case Operation::set_scissor: {
        auto const payload = read<RangePayload>(record);
        table.vkCmdSetScissor(commands, payload.first, payload.count, reinterpret_cast<VkRect2D const*>(extra_of<RangePayload>(record)));
        return;
    }
    case Operation::set_cull_mode:
        table.vkCmdSetCullMode(commands, read<FlagsPayload>(record).value);
        return;
    case Operation::set_front_face:
        table.vkCmdSetFrontFace(commands, static_cast<VkFrontFace>(read<FlagsPayload>(record).value));
        return;
    case Operation::set_depth_bias_enable:
        table.vkCmdSetDepthBiasEnable(commands, read<FlagsPayload>(record).value);
        return;
    case Operation::set_depth_bias: {
        auto const payload = read<DepthBiasPayload>(record);
        table.vkCmdSetDepthBias(commands, payload.constant_factor, payload.clamp, payload.slope_factor);
        return;
    }
    case Operation::blit_image: {
        auto const payload = read<ImageTransferPayload>(record);
        table.vkCmdBlitImage(commands, payload.source, payload.source_layout, payload.destination, payload.destination_layout, payload.region_count,
                             reinterpret_cast<VkImageBlit const*>(extra_of<ImageTransferPayload>(record)), payload.filter);
        return;
    }
    case Operation::resolve_image: {
        auto const payload = read<ImageTransferPayload>(record);
        table.vkCmdResolveImage(commands, payload.source, payload.source_layout, payload.destination, payload.destination_layout, payload.region_count,
                                reinterpret_cast<VkImageResolve const*>(extra_of<ImageTransferPayload>(record)));
        return;
    }
    case Operation::copy_image: {
        auto const payload = read<ImageTransferPayload>(record);
        table.vkCmdCopyImage(commands, payload.source, payload.source_layout, payload.destination, payload.destination_layout, payload.region_count,
                             reinterpret_cast<VkImageCopy const*>(extra_of<ImageTransferPayload>(record)));
        return;
    }
    case Operation::bind_pipeline: {
        auto const payload = read<BindPipelinePayload>(record);
        table.vkCmdBindPipeline(commands, payload.bind_point, payload.pipeline);
        return;
    }
    case Operation::set_primitive_topology:
        table.vkCmdSetPrimitiveTopology(commands, static_cast<VkPrimitiveTopology>(read<FlagsPayload>(record).value));
        return;
    case Operation::set_depth_test_enable:
        table.vkCmdSetDepthTestEnable(commands, read<FlagsPayload>(record).value);
        return;
    case Operation::set_depth_write_enable:
        table.vkCmdSetDepthWriteEnable(commands, read<FlagsPayload>(record).value);
        return;
    case Operation::set_depth_compare_operation:
        table.vkCmdSetDepthCompareOp(commands, static_cast<VkCompareOp>(read<FlagsPayload>(record).value));
        return;
    case Operation::set_stencil_test_enable:
        table.vkCmdSetStencilTestEnable(commands, read<FlagsPayload>(record).value);
        return;
    case Operation::set_stencil_operation: {
        auto const payload = read<StencilOperationPayload>(record);
        table.vkCmdSetStencilOp(commands, payload.faces, payload.fail_operation, payload.pass_operation, payload.depth_fail_operation, payload.compare_operation);
        return;
    }
    case Operation::set_stencil_compare_mask: {
        auto const payload = read<StencilValuePayload>(record);
        table.vkCmdSetStencilCompareMask(commands, payload.faces, payload.value);
        return;
    }
    case Operation::set_stencil_write_mask: {
        auto const payload = read<StencilValuePayload>(record);
        table.vkCmdSetStencilWriteMask(commands, payload.faces, payload.value);
        return;
    }
    case Operation::set_stencil_reference: {
        auto const payload = read<StencilValuePayload>(record);
        table.vkCmdSetStencilReference(commands, payload.faces, payload.value);
        return;
    }
    case Operation::bind_descriptor_sets: {
        auto const payload = read<BindDescriptorSetsPayload>(record);
        auto const* const sets = extra_of<BindDescriptorSetsPayload>(record);
        auto const* const offsets = sets + aligned(sizeof(VkDescriptorSet) * payload.set_count);
        table.vkCmdBindDescriptorSets(commands, payload.bind_point, payload.layout, payload.first_set, payload.set_count, reinterpret_cast<VkDescriptorSet const*>(sets),
                                      payload.dynamic_offset_count, payload.dynamic_offset_count == 0 ? nullptr : reinterpret_cast<std::uint32_t const*>(offsets));
        return;
    }
    case Operation::push_descriptor_set: {
        auto const payload = read<PushDescriptorSetPayload>(record);
        table.vkCmdPushDescriptorSetKHR(commands, payload.bind_point, payload.layout, payload.set, payload.write_count, payload.writes);
        return;
    }
    case Operation::bind_vertex_buffers: {
        auto const payload = read<BindVertexBuffersPayload>(record);
        auto const array_bytes = aligned(sizeof(VkDeviceSize) * payload.binding_count);
        auto const* const buffers = extra_of<BindVertexBuffersPayload>(record);
        auto const* const offsets = buffers + array_bytes;
        auto const* const sizes = offsets + array_bytes;
        auto const* const strides = sizes + (payload.has_sizes != 0 ? array_bytes : 0);
        table.vkCmdBindVertexBuffers2(commands, payload.first_binding, payload.binding_count, reinterpret_cast<VkBuffer const*>(buffers),
                                      reinterpret_cast<VkDeviceSize const*>(offsets), payload.has_sizes != 0 ? reinterpret_cast<VkDeviceSize const*>(sizes) : nullptr,
                                      payload.has_strides != 0 ? reinterpret_cast<VkDeviceSize const*>(strides) : nullptr);
        return;
    }
    case Operation::bind_index_buffer: {
        auto const payload = read<BindIndexBufferPayload>(record);
        table.vkCmdBindIndexBuffer(commands, payload.buffer, payload.offset, payload.index_type);
        return;
    }
    case Operation::draw_indexed: {
        auto const payload = read<DrawIndexedPayload>(record);
        table.vkCmdDrawIndexed(commands, payload.index_count, payload.instance_count, payload.first_index, payload.vertex_offset, payload.first_instance);
        return;
    }
    case Operation::draw: {
        auto const payload = read<DrawPayload>(record);
        table.vkCmdDraw(commands, payload.vertex_count, payload.instance_count, payload.first_vertex, payload.first_instance);
        return;
    }
    case Operation::copy_buffer: {
        auto const payload = read<CopyBufferPayload>(record);
        table.vkCmdCopyBuffer(commands, payload.source, payload.destination, payload.region_count,
                              reinterpret_cast<VkBufferCopy const*>(extra_of<CopyBufferPayload>(record)));
        return;
    }
    case Operation::copy_buffer_to_image: {
        auto const payload = read<BufferImageCopyPayload>(record);
        table.vkCmdCopyBufferToImage(commands, payload.buffer, payload.image, payload.layout, payload.region_count,
                                     reinterpret_cast<VkBufferImageCopy const*>(extra_of<BufferImageCopyPayload>(record)));
        return;
    }
    case Operation::copy_image_to_buffer: {
        auto const payload = read<BufferImageCopyPayload>(record);
        table.vkCmdCopyImageToBuffer(commands, payload.image, payload.layout, payload.buffer, payload.region_count,
                                     reinterpret_cast<VkBufferImageCopy const*>(extra_of<BufferImageCopyPayload>(record)));
        return;
    }
    case Operation::pipeline_barrier: {
        auto const dependency = read<VkDependencyInfo>(record);
        table.vkCmdPipelineBarrier2(commands, &dependency);
        return;
    }
    case Operation::begin_query: {
        auto const payload = read<QueryPayload>(record);
        table.vkCmdBeginQuery(commands, payload.pool, payload.query, payload.flags);
        return;
    }
    case Operation::end_query: {
        auto const payload = read<QueryPayload>(record);
        table.vkCmdEndQuery(commands, payload.pool, payload.query);
        return;
    }
    case Operation::write_timestamp: {
        auto const payload = read<QueryPayload>(record);
        table.vkCmdWriteTimestamp2(commands, payload.stage, payload.pool, payload.query);
        return;
    }
    case Operation::push_constants: {
        auto const payload = read<PushConstantsPayload>(record);
        table.vkCmdPushConstants(commands, payload.layout, payload.stages, payload.offset, payload.size, extra_of<PushConstantsPayload>(record));
        return;
    }
    }
}

void VulkanCommandStream::install_recorders() {
    vkBeginCommandBuffer = &record_begin_command_buffer;
    vkEndCommandBuffer = &record_end_command_buffer;
    vkCmdBeginRendering = &record_begin_rendering;
    vkCmdEndRendering = &record_end_rendering;
    vkCmdClearColorImage = &record_clear_color_image;
    vkCmdClearDepthStencilImage = &record_clear_depth_stencil_image;
    vkCmdClearAttachments = &record_clear_attachments;
    vkCmdSetViewport = &record_set_viewport;
    vkCmdSetScissor = &record_set_scissor;
    vkCmdSetCullMode = &record_set_cull_mode;
    vkCmdSetFrontFace = &record_set_front_face;
    vkCmdSetDepthBiasEnable = &record_set_depth_bias_enable;
    vkCmdSetDepthBias = &record_set_depth_bias;
    vkCmdBlitImage = &record_blit_image;
    vkCmdResolveImage = &record_resolve_image;
    vkCmdCopyImage = &record_copy_image;
    vkCmdBindPipeline = &record_bind_pipeline;
    vkCmdSetPrimitiveTopology = &record_set_primitive_topology;
    vkCmdSetDepthTestEnable = &record_set_depth_test_enable;
    vkCmdSetDepthWriteEnable = &record_set_depth_write_enable;
    vkCmdSetDepthCompareOp = &record_set_depth_compare_operation;
    vkCmdSetStencilTestEnable = &record_set_stencil_test_enable;
    vkCmdSetStencilOp = &record_set_stencil_operation;
    vkCmdSetStencilCompareMask = &record_set_stencil_compare_mask;
    vkCmdSetStencilWriteMask = &record_set_stencil_write_mask;
    vkCmdSetStencilReference = &record_set_stencil_reference;
    vkCmdBindDescriptorSets = &record_bind_descriptor_sets;
    vkCmdPushDescriptorSetKHR = &record_push_descriptor_set;
    vkCmdBindVertexBuffers2 = &record_bind_vertex_buffers;
    vkCmdBindIndexBuffer = &record_bind_index_buffer;
    vkCmdDrawIndexed = &record_draw_indexed;
    vkCmdDraw = &record_draw;
    vkCmdCopyBuffer = &record_copy_buffer;
    vkCmdCopyBufferToImage = &record_copy_buffer_to_image;
    vkCmdCopyImageToBuffer = &record_copy_image_to_buffer;
    vkCmdPipelineBarrier2 = &record_pipeline_barrier;
    vkCmdBeginQuery = &record_begin_query;
    vkCmdEndQuery = &record_end_query;
    vkCmdWriteTimestamp2 = &record_write_timestamp;
    vkCmdPushConstants = &record_push_constants;
}

VKAPI_ATTR VkResult VKAPI_CALL VulkanCommandStream::record_begin_command_buffer(VkCommandBuffer command_buffer, VkCommandBufferBeginInfo const* begin_info) {
    recording_stream->write(Operation::begin_command_buffer, command_buffer, FlagsPayload{.value = begin_info->flags}, 0);
    return VK_SUCCESS;
}

VKAPI_ATTR VkResult VKAPI_CALL VulkanCommandStream::record_end_command_buffer(VkCommandBuffer command_buffer) {
    recording_stream->write(Operation::end_command_buffer, command_buffer, EmptyPayload{}, 0);
    return VK_SUCCESS;
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_begin_rendering(VkCommandBuffer command_buffer, VkRenderingInfo const* rendering_info) {
    auto const color_count = rendering_info->colorAttachmentCount;
    auto const extra_bytes = placed_bytes(rendering_info->pColorAttachments, color_count) + placed_bytes(rendering_info->pDepthAttachment, 1) +
                             placed_bytes(rendering_info->pStencilAttachment, 1);
    auto* const stream = recording_stream;
    auto* extra = stream->write(Operation::begin_rendering, command_buffer, *rendering_info, extra_bytes);
    auto* const record_payload = extra - aligned(HEADER_BYTES + sizeof(VkRenderingInfo)) + HEADER_BYTES;
    auto information = *rendering_info;
    information.pColorAttachments = place(extra, rendering_info->pColorAttachments, color_count);
    information.pDepthAttachment = place(extra, rendering_info->pDepthAttachment, 1);
    information.pStencilAttachment = place(extra, rendering_info->pStencilAttachment, 1);
    std::memcpy(record_payload, &information, sizeof(information));
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_end_rendering(VkCommandBuffer command_buffer) {
    auto* const stream = recording_stream;
    stream->write(Operation::end_rendering, command_buffer, EmptyPayload{}, 0);
    if (stream->unpublished_records >= BATCH_RECORDS / 4) {
        stream->publish();
    }
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_clear_color_image(VkCommandBuffer command_buffer, VkImage image, VkImageLayout layout,
                                                                         VkClearColorValue const* color, std::uint32_t range_count,
                                                                         VkImageSubresourceRange const* ranges) {
    auto* extra = recording_stream->write(Operation::clear_color_image, command_buffer,
                                          ClearColorPayload{.image = image, .layout = layout, .range_count = range_count, .color = *color},
                                          placed_bytes(ranges, range_count));
    place(extra, ranges, range_count);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_clear_depth_stencil_image(VkCommandBuffer command_buffer, VkImage image, VkImageLayout layout,
                                                                                 VkClearDepthStencilValue const* depth_stencil, std::uint32_t range_count,
                                                                                 VkImageSubresourceRange const* ranges) {
    auto* extra = recording_stream->write(
        Operation::clear_depth_stencil_image, command_buffer,
        ClearDepthStencilPayload{.image = image, .layout = layout, .range_count = range_count, .depth_stencil = *depth_stencil}, placed_bytes(ranges, range_count));
    place(extra, ranges, range_count);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_clear_attachments(VkCommandBuffer command_buffer, std::uint32_t attachment_count,
                                                                         VkClearAttachment const* attachments, std::uint32_t rectangle_count,
                                                                         VkClearRect const* rectangles) {
    auto* extra = recording_stream->write(Operation::clear_attachments, command_buffer,
                                          ClearAttachmentsPayload{.attachment_count = attachment_count, .rectangle_count = rectangle_count},
                                          aligned(sizeof(VkClearAttachment) * attachment_count) + aligned(sizeof(VkClearRect) * rectangle_count));
    place(extra, attachments, attachment_count);
    place(extra, rectangles, rectangle_count);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_set_viewport(VkCommandBuffer command_buffer, std::uint32_t first_viewport, std::uint32_t viewport_count,
                                                                    VkViewport const* viewports) {
    auto* extra = recording_stream->write(Operation::set_viewport, command_buffer, RangePayload{.first = first_viewport, .count = viewport_count},
                                          placed_bytes(viewports, viewport_count));
    place(extra, viewports, viewport_count);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_set_scissor(VkCommandBuffer command_buffer, std::uint32_t first_scissor, std::uint32_t scissor_count,
                                                                   VkRect2D const* scissors) {
    auto* extra = recording_stream->write(Operation::set_scissor, command_buffer, RangePayload{.first = first_scissor, .count = scissor_count},
                                          placed_bytes(scissors, scissor_count));
    place(extra, scissors, scissor_count);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_set_cull_mode(VkCommandBuffer command_buffer, VkCullModeFlags cull_mode) {
    recording_stream->write(Operation::set_cull_mode, command_buffer, FlagsPayload{.value = cull_mode}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_set_front_face(VkCommandBuffer command_buffer, VkFrontFace front_face) {
    recording_stream->write(Operation::set_front_face, command_buffer, FlagsPayload{.value = static_cast<std::uint32_t>(front_face)}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_set_depth_bias_enable(VkCommandBuffer command_buffer, VkBool32 enabled) {
    recording_stream->write(Operation::set_depth_bias_enable, command_buffer, FlagsPayload{.value = enabled}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_set_depth_bias(VkCommandBuffer command_buffer, float constant_factor, float clamp, float slope_factor) {
    recording_stream->write(Operation::set_depth_bias, command_buffer,
                            DepthBiasPayload{.constant_factor = constant_factor, .clamp = clamp, .slope_factor = slope_factor}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_blit_image(VkCommandBuffer command_buffer, VkImage source, VkImageLayout source_layout, VkImage destination,
                                                                  VkImageLayout destination_layout, std::uint32_t region_count, VkImageBlit const* regions,
                                                                  VkFilter filter) {
    auto* extra = recording_stream->write(Operation::blit_image, command_buffer,
                                          ImageTransferPayload{
                                              .source = source,
                                              .destination = destination,
                                              .source_layout = source_layout,
                                              .destination_layout = destination_layout,
                                              .region_count = region_count,
                                              .filter = filter,
                                          },
                                          placed_bytes(regions, region_count));
    place(extra, regions, region_count);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_resolve_image(VkCommandBuffer command_buffer, VkImage source, VkImageLayout source_layout,
                                                                     VkImage destination, VkImageLayout destination_layout, std::uint32_t region_count,
                                                                     VkImageResolve const* regions) {
    auto* extra = recording_stream->write(Operation::resolve_image, command_buffer,
                                          ImageTransferPayload{
                                              .source = source,
                                              .destination = destination,
                                              .source_layout = source_layout,
                                              .destination_layout = destination_layout,
                                              .region_count = region_count,
                                          },
                                          placed_bytes(regions, region_count));
    place(extra, regions, region_count);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_copy_image(VkCommandBuffer command_buffer, VkImage source, VkImageLayout source_layout, VkImage destination,
                                                                  VkImageLayout destination_layout, std::uint32_t region_count, VkImageCopy const* regions) {
    auto* extra = recording_stream->write(Operation::copy_image, command_buffer,
                                          ImageTransferPayload{
                                              .source = source,
                                              .destination = destination,
                                              .source_layout = source_layout,
                                              .destination_layout = destination_layout,
                                              .region_count = region_count,
                                          },
                                          placed_bytes(regions, region_count));
    place(extra, regions, region_count);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_bind_pipeline(VkCommandBuffer command_buffer, VkPipelineBindPoint bind_point, VkPipeline pipeline) {
    recording_stream->write(Operation::bind_pipeline, command_buffer, BindPipelinePayload{.pipeline = pipeline, .bind_point = bind_point}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_set_primitive_topology(VkCommandBuffer command_buffer, VkPrimitiveTopology topology) {
    recording_stream->write(Operation::set_primitive_topology, command_buffer, FlagsPayload{.value = static_cast<std::uint32_t>(topology)}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_set_depth_test_enable(VkCommandBuffer command_buffer, VkBool32 enabled) {
    recording_stream->write(Operation::set_depth_test_enable, command_buffer, FlagsPayload{.value = enabled}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_set_depth_write_enable(VkCommandBuffer command_buffer, VkBool32 enabled) {
    recording_stream->write(Operation::set_depth_write_enable, command_buffer, FlagsPayload{.value = enabled}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_set_depth_compare_operation(VkCommandBuffer command_buffer, VkCompareOp operation) {
    recording_stream->write(Operation::set_depth_compare_operation, command_buffer, FlagsPayload{.value = static_cast<std::uint32_t>(operation)}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_set_stencil_test_enable(VkCommandBuffer command_buffer, VkBool32 enabled) {
    recording_stream->write(Operation::set_stencil_test_enable, command_buffer, FlagsPayload{.value = enabled}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_set_stencil_operation(VkCommandBuffer command_buffer, VkStencilFaceFlags faces, VkStencilOp fail_operation,
                                                                             VkStencilOp pass_operation, VkStencilOp depth_fail_operation,
                                                                             VkCompareOp compare_operation) {
    recording_stream->write(Operation::set_stencil_operation, command_buffer,
                            StencilOperationPayload{
                                .faces = faces,
                                .fail_operation = fail_operation,
                                .pass_operation = pass_operation,
                                .depth_fail_operation = depth_fail_operation,
                                .compare_operation = compare_operation,
                            },
                            0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_set_stencil_compare_mask(VkCommandBuffer command_buffer, VkStencilFaceFlags faces, std::uint32_t mask) {
    recording_stream->write(Operation::set_stencil_compare_mask, command_buffer, StencilValuePayload{.faces = faces, .value = mask}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_set_stencil_write_mask(VkCommandBuffer command_buffer, VkStencilFaceFlags faces, std::uint32_t mask) {
    recording_stream->write(Operation::set_stencil_write_mask, command_buffer, StencilValuePayload{.faces = faces, .value = mask}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_set_stencil_reference(VkCommandBuffer command_buffer, VkStencilFaceFlags faces, std::uint32_t reference) {
    recording_stream->write(Operation::set_stencil_reference, command_buffer, StencilValuePayload{.faces = faces, .value = reference}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_bind_descriptor_sets(VkCommandBuffer command_buffer, VkPipelineBindPoint bind_point,
                                                                            VkPipelineLayout layout, std::uint32_t first_set, std::uint32_t set_count,
                                                                            VkDescriptorSet const* sets, std::uint32_t dynamic_offset_count,
                                                                            std::uint32_t const* dynamic_offsets) {
    auto* extra = recording_stream->write(Operation::bind_descriptor_sets, command_buffer,
                                          BindDescriptorSetsPayload{
                                              .layout = layout,
                                              .bind_point = bind_point,
                                              .first_set = first_set,
                                              .set_count = set_count,
                                              .dynamic_offset_count = dynamic_offset_count,
                                          },
                                          aligned(sizeof(VkDescriptorSet) * set_count) + placed_bytes(dynamic_offsets, dynamic_offset_count));
    place(extra, sets, set_count);
    place(extra, dynamic_offsets, dynamic_offset_count);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_push_descriptor_set(VkCommandBuffer command_buffer, VkPipelineBindPoint bind_point, VkPipelineLayout layout,
                                                                           std::uint32_t set, std::uint32_t write_count, VkWriteDescriptorSet const* writes) {
    auto extra_bytes = placed_bytes(writes, write_count);
    for (std::uint32_t index = 0; index < write_count; ++index) {
        extra_bytes += placed_bytes(writes[index].pImageInfo, writes[index].descriptorCount);
        extra_bytes += placed_bytes(writes[index].pBufferInfo, writes[index].descriptorCount);
    }
    auto* const stream = recording_stream;
    auto* extra = stream->write(Operation::push_descriptor_set, command_buffer, PushDescriptorSetPayload{}, extra_bytes);
    auto* const record_payload = extra - aligned(HEADER_BYTES + sizeof(PushDescriptorSetPayload)) + HEADER_BYTES;
    auto* const placed_writes = place(extra, writes, write_count);
    for (std::uint32_t index = 0; index < write_count; ++index) {
        placed_writes[index].pImageInfo = place(extra, writes[index].pImageInfo, writes[index].descriptorCount);
        placed_writes[index].pBufferInfo = place(extra, writes[index].pBufferInfo, writes[index].descriptorCount);
    }
    PushDescriptorSetPayload const payload = {.layout = layout, .bind_point = bind_point, .set = set, .write_count = write_count, .writes = placed_writes};
    std::memcpy(record_payload, &payload, sizeof(payload));
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_bind_vertex_buffers(VkCommandBuffer command_buffer, std::uint32_t first_binding,
                                                                           std::uint32_t binding_count, VkBuffer const* buffers, VkDeviceSize const* offsets,
                                                                           VkDeviceSize const* sizes, VkDeviceSize const* strides) {
    auto const array_bytes = aligned(sizeof(VkDeviceSize) * binding_count);
    auto* extra = recording_stream->write(Operation::bind_vertex_buffers, command_buffer,
                                          BindVertexBuffersPayload{
                                              .first_binding = first_binding,
                                              .binding_count = binding_count,
                                              .has_sizes = sizes != nullptr ? 1u : 0u,
                                              .has_strides = strides != nullptr ? 1u : 0u,
                                          },
                                          array_bytes * 2 + placed_bytes(sizes, binding_count) + placed_bytes(strides, binding_count));
    place(extra, buffers, binding_count);
    place(extra, offsets, binding_count);
    place(extra, sizes, binding_count);
    place(extra, strides, binding_count);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_bind_index_buffer(VkCommandBuffer command_buffer, VkBuffer buffer, VkDeviceSize offset,
                                                                         VkIndexType index_type) {
    recording_stream->write(Operation::bind_index_buffer, command_buffer, BindIndexBufferPayload{.buffer = buffer, .offset = offset, .index_type = index_type}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_draw_indexed(VkCommandBuffer command_buffer, std::uint32_t index_count, std::uint32_t instance_count,
                                                                    std::uint32_t first_index, std::int32_t vertex_offset, std::uint32_t first_instance) {
    recording_stream->write(Operation::draw_indexed, command_buffer,
                            DrawIndexedPayload{
                                .index_count = index_count,
                                .instance_count = instance_count,
                                .first_index = first_index,
                                .vertex_offset = vertex_offset,
                                .first_instance = first_instance,
                            },
                            0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_draw(VkCommandBuffer command_buffer, std::uint32_t vertex_count, std::uint32_t instance_count,
                                                            std::uint32_t first_vertex, std::uint32_t first_instance) {
    recording_stream->write(
        Operation::draw, command_buffer,
        DrawPayload{.vertex_count = vertex_count, .instance_count = instance_count, .first_vertex = first_vertex, .first_instance = first_instance}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_copy_buffer(VkCommandBuffer command_buffer, VkBuffer source, VkBuffer destination,
                                                                   std::uint32_t region_count, VkBufferCopy const* regions) {
    auto* extra = recording_stream->write(Operation::copy_buffer, command_buffer,
                                          CopyBufferPayload{.source = source, .destination = destination, .region_count = region_count},
                                          placed_bytes(regions, region_count));
    place(extra, regions, region_count);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_copy_buffer_to_image(VkCommandBuffer command_buffer, VkBuffer source, VkImage destination,
                                                                            VkImageLayout destination_layout, std::uint32_t region_count,
                                                                            VkBufferImageCopy const* regions) {
    auto* extra = recording_stream->write(
        Operation::copy_buffer_to_image, command_buffer,
        BufferImageCopyPayload{.buffer = source, .image = destination, .layout = destination_layout, .region_count = region_count},
        placed_bytes(regions, region_count));
    place(extra, regions, region_count);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_copy_image_to_buffer(VkCommandBuffer command_buffer, VkImage source, VkImageLayout source_layout,
                                                                            VkBuffer destination, std::uint32_t region_count, VkBufferImageCopy const* regions) {
    auto* extra = recording_stream->write(
        Operation::copy_image_to_buffer, command_buffer,
        BufferImageCopyPayload{.buffer = destination, .image = source, .layout = source_layout, .region_count = region_count}, placed_bytes(regions, region_count));
    place(extra, regions, region_count);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_pipeline_barrier(VkCommandBuffer command_buffer, VkDependencyInfo const* dependency) {
    auto const extra_bytes = placed_bytes(dependency->pMemoryBarriers, dependency->memoryBarrierCount) +
                             placed_bytes(dependency->pBufferMemoryBarriers, dependency->bufferMemoryBarrierCount) +
                             placed_bytes(dependency->pImageMemoryBarriers, dependency->imageMemoryBarrierCount);
    auto* extra = recording_stream->write(Operation::pipeline_barrier, command_buffer, *dependency, extra_bytes);
    auto* const record_payload = extra - aligned(HEADER_BYTES + sizeof(VkDependencyInfo)) + HEADER_BYTES;
    auto information = *dependency;
    information.pMemoryBarriers = place(extra, dependency->pMemoryBarriers, dependency->memoryBarrierCount);
    information.pBufferMemoryBarriers = place(extra, dependency->pBufferMemoryBarriers, dependency->bufferMemoryBarrierCount);
    information.pImageMemoryBarriers = place(extra, dependency->pImageMemoryBarriers, dependency->imageMemoryBarrierCount);
    std::memcpy(record_payload, &information, sizeof(information));
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_begin_query(VkCommandBuffer command_buffer, VkQueryPool pool, std::uint32_t query,
                                                                   VkQueryControlFlags flags) {
    recording_stream->write(Operation::begin_query, command_buffer, QueryPayload{.pool = pool, .query = query, .flags = flags}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_end_query(VkCommandBuffer command_buffer, VkQueryPool pool, std::uint32_t query) {
    recording_stream->write(Operation::end_query, command_buffer, QueryPayload{.pool = pool, .query = query}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_write_timestamp(VkCommandBuffer command_buffer, VkPipelineStageFlags2 stage, VkQueryPool pool,
                                                                       std::uint32_t query) {
    recording_stream->write(Operation::write_timestamp, command_buffer, QueryPayload{.pool = pool, .stage = stage, .query = query}, 0);
}

VKAPI_ATTR void VKAPI_CALL VulkanCommandStream::record_push_constants(VkCommandBuffer command_buffer, VkPipelineLayout layout, VkShaderStageFlags stages,
                                                                      std::uint32_t offset, std::uint32_t size, void const* values) {
    auto* const extra = recording_stream->write(Operation::push_constants, command_buffer,
                                                PushConstantsPayload{.layout = layout, .stages = stages, .offset = offset, .size = size}, size);
    std::memcpy(extra, values, size);
}

}
