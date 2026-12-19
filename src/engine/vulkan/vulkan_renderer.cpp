#include "engine/vulkan/vulkan_renderer.hpp"

#include "engine/allege.hpp"
#include "engine/application_callback_handler.hpp"
#include "engine/bitmap_conversion.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/shader.hpp"
#include "engine/shader_setup_pass.hpp"
#include "engine/vulkan/vulkan_dynamic_draw.hpp"
#include "engine/vulkan/vulkan_frame_buffer.hpp"
#include "engine/vulkan/vulkan_index_buffer.hpp"
#include "engine/vulkan/vulkan_not_implemented.hpp"
#include "engine/vulkan/vulkan_occlusion_query.hpp"
#include "engine/vulkan/vulkan_program_builder.hpp"
#include "engine/vulkan/vulkan_read_color_pixels_cache.hpp"
#include "engine/vulkan/vulkan_render_buffer.hpp"
#include "engine/vulkan/vulkan_render_program.hpp"
#include "engine/vulkan/vulkan_result.hpp"
#include "engine/vulkan/vulkan_shader_proxy.hpp"
#include "engine/vulkan/vulkan_state_block.hpp"
#include "engine/vulkan/vulkan_texture.hpp"
#include "engine/vulkan/vulkan_vertex_buffer.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace engine::vulkan {

namespace {
constexpr std::uint32_t VULKAN_CONVENTIONS = 0;
constexpr std::uint32_t OCCLUSION_QUERY_GROUP_COUNT = 4096;
constexpr std::uint32_t TIMESTAMP_QUERY_GROUP_COUNT = 1024;
}

VulkanRenderer*& VulkanRenderer::instance() {
    static VulkanRenderer* renderer = nullptr;
    return renderer;
}

RendererProbe VulkanRenderer::probe(VulkanPlatform const& platform) {
    RendererProbe result = {.backend = RendererBackend::vulkan};
    auto const probe_instance = VulkanInstance::create(platform);
    if (!probe_instance.has_value()) {
        result.reason = "no usable Vulkan loader or instance";
        return result;
    }
    auto const selected = VulkanPhysicalDevice::select(*probe_instance, platform, result.reason);
    if (!selected.has_value()) {
        return result;
    }
    if (!VulkanDevice::create(*selected).has_value()) {
        result.reason = "cannot create Vulkan device";
        return result;
    }
    result.usable = true;
    result.software = selected->is_software();
    result.device_name = selected->name() + " (Vulkan " + selected->api_version_text() + ")";
    return result;
}

VulkanRenderer::VulkanRenderer(std::unique_ptr<VulkanPlatform> vulkan_platform) : Renderer(&VULKAN_CONVENTIONS), platform(std::move(vulkan_platform)) {
    ASSERT(instance() == nullptr);
    instance() = this;
    auto& flags = RendererStaticFlags::instance();
    flags.mrt_srgb_write_behaviour = MrtSrgbWriteBehaviour::independent;
    flags.core_profile_context = true;
    context.renderer = this;
}

VulkanRenderer::~VulkanRenderer() {
    command_stream.stop();
    if (device.has_value()) {
        device->wait_idle();
    }
    instance() = nullptr;
}

RendererContext* VulkanRenderer::get_context(bool* needs_lock) const {
    *needs_lock = false;
    return &context;
}

bool VulkanRenderer::is_software_renderer() {
    return physical_device.has_value() && physical_device->is_software();
}

bool VulkanRenderer::init(RendererFeatures const* features, VirtualRealityDevice* display) {
    RendererContextLock const context_lock(this);
    leveled_log()(LogLevel::detail, "%s\n", "VulkanRenderer::init...");
    if (!create_device_objects()) {
        log_error("FATAL ERROR: %s\n", "Vulkan not available");
        deinit();
        return false;
    }
    return Renderer::init(features, display);
}

bool VulkanRenderer::create_device_objects() {
    deletion_queue.open();
    vulkan_instance = VulkanInstance::create(*platform);
    if (!vulkan_instance.has_value()) {
        return false;
    }
    std::string reason;
    physical_device = VulkanPhysicalDevice::select(*vulkan_instance, *platform, reason);
    if (!physical_device.has_value()) {
        log_error("Vulkan: %s\n", reason.c_str());
        return false;
    }
    physical_device->log_capabilities();
    device = VulkanDevice::create(*physical_device);
    if (!device.has_value()) {
        return false;
    }
    memory_allocator = VulkanMemoryAllocator::create(vulkan_instance->get(), *physical_device, device->get());
    if (!memory_allocator.has_value()) {
        return false;
    }
    VkSemaphoreTypeCreateInfo const timeline_type = {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO,
        .semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE,
        .initialValue = 0,
    };
    VkSemaphoreCreateInfo const timeline_description = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = &timeline_type};
    VkSemaphore timeline = VK_NULL_HANDLE;
    if (!VulkanResult::succeeded(vkCreateSemaphore(device->get(), &timeline_description, nullptr, &timeline), "vkCreateSemaphore")) {
        return false;
    }
    frame_timeline = VulkanDeviceObject<VkSemaphore>(device->get(), timeline, vkDestroySemaphore);
    command_pool_resetter.start(device->get(), timeline);
    submitted_frame_count = 0;
    frames.clear();
    for (std::size_t index = 0; index < MAX_FRAMES_IN_FLIGHT; ++index) {
        auto frame = VulkanFrame::create(device->get(), physical_device->graphics_queue_family);
        if (!frame.has_value()) {
            return false;
        }
        frames.push_back(std::move(*frame));
    }
    frame_index = 0;
    present_pass = VulkanPresentPass::create(device->get());
    if (!present_pass.has_value()) {
        return false;
    }
    queue.configure(device->graphics_queue());
    command_stream.start(device->get());
    format_table.initialize(physical_device->handle);
    format_table.log();
    auto const& limits = physical_device->properties.limits;
    sampler_cache.initialize(device->get(), physical_device->features.samplerAnisotropy != VK_FALSE ? limits.maxSamplerAnisotropy : 1.0f,
                             limits.maxSamplerLodBias);
    if (!uploader.initialize(*this, device->get(), memory_allocator->get(), queue, physical_device->graphics_queue_family)) {
        return false;
    }
    if (!occlusion_query_pool.initialize(device->get(), VK_QUERY_TYPE_OCCLUSION, OCCLUSION_QUERY_GROUP_COUNT, 1)) {
        return false;
    }
    if (limits.timestampComputeAndGraphics != VK_FALSE && !timestamp_query_pool.initialize(device->get(), VK_QUERY_TYPE_TIMESTAMP, TIMESTAMP_QUERY_GROUP_COUNT, 2)) {
        return false;
    }
    enumerate_multisample_modes();
    if (!pipeline_cache.initialize(device->get(), physical_device->depth_clip_control)) {
        return false;
    }
    if (!frame_ring.initialize(device->get(), memory_allocator->get(), pipeline_cache.uniform_set_layout(), frames.size(), limits.minUniformBufferOffsetAlignment,
                               sizeof(VulkanStateBlock), std::min<VkDeviceSize>(limits.maxUniformBufferRange, VulkanFrameRing::ENVIRONMENT_RANGE_BYTES))) {
        return false;
    }
    auto const fallback_samples = multisample_modes.size() > 1 ? multisample_modes[1] : VK_SAMPLE_COUNT_1_BIT;
    return fallback_textures.initialize(device->get(), memory_allocator->get(), uploader, VK_FORMAT_D32_SFLOAT, fallback_samples);
}

void VulkanRenderer::enumerate_multisample_modes() {
    auto const& limits = physical_device->properties.limits;
    auto const supported = limits.framebufferColorSampleCounts & limits.framebufferDepthSampleCounts & limits.sampledImageColorSampleCounts;
    leveled_log()(LogLevel::detail, "%s\n", "MultiSample types:");
    multisample_modes = {VK_SAMPLE_COUNT_1_BIT};
    for (auto const count : {VK_SAMPLE_COUNT_2_BIT, VK_SAMPLE_COUNT_4_BIT, VK_SAMPLE_COUNT_8_BIT, VK_SAMPLE_COUNT_16_BIT}) {
        if ((supported & count) == 0) {
            continue;
        }
        multisample_modes.push_back(count);
        log_detail("  MSAA %dX\n", static_cast<int>(count));
    }
}

VkSampleCountFlagBits VulkanRenderer::multisample_count(std::uint8_t* mode) const {
    if (*mode < multisample_modes.size()) {
        return multisample_modes[*mode];
    }
    *mode = 0;
    return VK_SAMPLE_COUNT_1_BIT;
}

VkDevice VulkanRenderer::device_handle() const {
    return device.has_value() ? device->get() : VK_NULL_HANDLE;
}

VmaAllocator VulkanRenderer::allocator_handle() const {
    return memory_allocator.has_value() ? memory_allocator->get() : VK_NULL_HANDLE;
}

VkPhysicalDeviceProperties const& VulkanRenderer::physical_device_properties() const {
    return physical_device->properties;
}

bool VulkanRenderer::negative_one_to_one_depth() const {
    return physical_device.has_value() && physical_device->depth_clip_control;
}

VulkanDefaultFrameBuffer* VulkanRenderer::default_frame_buffer() {
    return window_image.has_value() ? &*window_image : nullptr;
}

void VulkanRenderer::deinit() {
    RendererContextLock const context_lock(this);
    Renderer::deinit();
    command_stream.stop();
    if (device.has_value()) {
        device->wait_idle();
    }
    command_pool_resetter.stop();
    log_detail("Vulkan: %llu frames presented, %llu command buffer submits\n", static_cast<unsigned long long>(presented_frame_count),
               static_cast<unsigned long long>(submitted_frame_count));
    log_detail("Vulkan: %u shader modules compiled, %u failed, %zu pipelines\n", VulkanShaderProxy::compiled_modules.load(),
               VulkanShaderProxy::failed_modules.load(), pipeline_cache.pipeline_count());
    context.window_image_changed();
    context.reset_bindings();
    fallback_textures.shutdown();
    frame_ring.shutdown();
    pipeline_cache.shutdown();
    input_layout_cache.clear();
    uploader.shutdown();
    occlusion_query_pool.shutdown();
    timestamp_query_pool.shutdown();
    sampler_cache.shutdown();
    window_image.reset();
    swapchain.reset();
    surface.reset();
    present_pass.reset();
    frames.clear();
    frame_timeline.reset();
    deletion_queue.close();
    memory_allocator.reset();
    device.reset();
    physical_device.reset();
    vulkan_instance.reset();
    window_created = false;
    recording = false;
}

bool VulkanRenderer::can_create_window() const {
    if (window_created) {
        log_error("FATAL ERROR: %s\n", "already created!!");
        return false;
    }
    if (!device.has_value()) {
        log_error("FATAL ERROR: %s\n", "not init'd!!");
        return false;
    }
    return true;
}

VkInstance VulkanRenderer::instance_handle() const {
    return vulkan_instance.has_value() ? vulkan_instance->get() : VK_NULL_HANDLE;
}

bool VulkanRenderer::create_swapchain(VkSurfaceKHR surface_handle, BackBufferSize const* window_size, bool vertical_sync_requested, bool depth_buffer) {
    surface = VulkanSurface(vulkan_instance->get(), surface_handle);
    back_buffer_size() = {.width = std::max(window_size->width, 1), .height = std::max(window_size->height, 1)};
    requested_back_buffer_size = {};
    requested_resize_type = 0;
    vertical_sync = vertical_sync_requested;
    window_depth_buffer = depth_buffer;
    viewport_cache() = {.x = 0, .y = 0, .width = back_buffer_size().width, .height = back_buffer_size().height};
    context.draw_state.viewport = viewport_cache();
    return recreate_swapchain();
}

bool VulkanRenderer::recreate_swapchain() {
    if (recording) {
        flush_commands();
    }
    command_stream.drain();
    device->wait_idle();
    auto const previous = swapchain.has_value() ? swapchain->get() : VK_NULL_HANDLE;
    auto created = VulkanSwapchain::create(*physical_device, device->get(), surface.get(), back_buffer_size(), vertical_sync, previous);
    if (!created.has_value()) {
        swapchain_outdated = true;
        return false;
    }
    swapchain = std::move(created);
    swapchain_outdated = false;
    if (!present_pass->prepare(swapchain->format)) {
        return false;
    }
    if (!window_image.has_value() || window_image->extent.width != swapchain->extent.width || window_image->extent.height != swapchain->extent.height) {
        context.window_image_changed();
        window_image.reset();
        auto const depth_format = window_depth_buffer ? format_table.entry(PixelFormat::depth24_stencil8, false).format : VK_FORMAT_UNDEFINED;
        window_image = VulkanDefaultFrameBuffer::create(device->get(), memory_allocator->get(), swapchain->extent, depth_format);
    }
    return window_image.has_value();
}

void VulkanRenderer::finish_window_creation(BackBufferSize const* window_size) {
    window_created = true;
    initialize_device_state(window_size, &back_buffer_size());
}

void VulkanRenderer::release_swapchain() {
    if (recording) {
        flush_commands();
        auto const& frame = frames[frame_index];
        command_pool_resetter.schedule(frame.command_pool.get(), frame.completion_value);
    }
    command_stream.drain();
    if (device.has_value()) {
        device->wait_idle();
    }
    context.window_image_changed();
    recording = false;
    window_image.reset();
    swapchain.reset();
    surface.reset();
}

void VulkanRenderer::resize_back_buffer(BackBufferSize const* size, std::int32_t resize_type) {
    RendererContextLock const context_lock(this);
    if (requested_back_buffer_size.width == size->width && requested_back_buffer_size.height == size->height && requested_resize_type == resize_type) {
        return;
    }
    requested_back_buffer_size = *size;
    requested_resize_type = resize_type;
    if (!device.has_value()) {
        return;
    }
    if (window_fullscreen_mode() != FullscreenMode::native && size->width > 0 && size->height > 0 && resize_type != 1) {
        back_buffer_size() = {.width = std::max(size->width, 1), .height = std::max(size->height, 1)};
        swapchain_outdated = true;
    }
    if (window_created) {
        renderer_listener()->on_resize(size->width, size->height, resize_type);
    }
}

void VulkanRenderer::set_vertical_sync(bool enabled) {
    if (vertical_sync == enabled) {
        return;
    }
    vertical_sync = enabled;
    swapchain_outdated = true;
}

void VulkanRenderer::present_frame(std::vector<void (*)()> const& before_hooks, std::vector<void (*)()> const& after_hooks) {
    if (present_active) {
        return;
    }
    auto const& size = back_buffer_size();
    if (size.width < 1 || size.height < 1 || !device.has_value() || !surface.get()) {
        return;
    }
    present_active = true;
    renderer_listener()->update();
    {
        RendererContextLock const context_lock(this);
        if (begin_frame()) {
            renderer_listener()->render(context_lock.context);
            for (auto hook : before_hooks) {
                hook();
            }
            end_frame();
            for (auto hook : after_hooks) {
                hook();
            }
        }
        renderer_listener()->finish_frame();
    }
    present_active = false;
}

bool VulkanRenderer::begin_frame() {
    if (command_stream.take_swapchain_outdated()) {
        swapchain_outdated = true;
    }
    if (swapchain_outdated && !recreate_swapchain()) {
        return false;
    }
    if (!swapchain.has_value() || !window_image.has_value()) {
        return false;
    }
    if (!start_recording()) {
        return false;
    }
    if (window_image->color.layout == VK_IMAGE_LAYOUT_UNDEFINED) {
        window_image->clear(frames[frame_index].commands, VkClearColorValue{.float32 = {0.0f, 0.0f, 0.0f, 1.0f}});
    }
    return true;
}

bool VulkanRenderer::start_recording() {
    if (recording) {
        return true;
    }
    if (!device.has_value() || frames.empty()) {
        return false;
    }
    auto& frame = frames[frame_index];
    auto const& oldest_allowed_frame = frames[(frame_index + frames.size() - frames_in_flight()) % frames.size()];
    auto const timeline = frame_timeline.get();
    VkSemaphoreWaitInfo const wait = {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO,
        .semaphoreCount = 1,
        .pSemaphores = &timeline,
        .pValues = &oldest_allowed_frame.completion_value,
    };
    if (!VulkanResult::succeeded(vkWaitSemaphores(device->get(), &wait, UINT64_MAX), "vkWaitSemaphores")) {
        return false;
    }
    std::uint64_t completed = 0;
    vkGetSemaphoreCounterValue(device->get(), timeline, &completed);
    deletion_queue.drain(completed);
    command_pool_resetter.wait_until_reset(frame.command_pool.get());
    frame.forget_commands();
    frame_ring.begin_frame(frame_index);
    recording = frame.begin_commands();
    return recording;
}

std::size_t VulkanRenderer::frames_in_flight() const {
    if (frame_latency_mode() == FrameLatencyMode::none) {
        return frames.size();
    }
    return std::min(static_cast<std::size_t>(frame_latency_mode()), frames.size());
}

VkCommandBuffer VulkanRenderer::current_commands() {
    if (!start_recording()) {
        return VK_NULL_HANDLE;
    }
    return frames[frame_index].commands;
}

VkCommandBuffer VulkanRenderer::update_commands(VulkanImage const& image, VkImageLayout settled_layout) {
    auto* const commands = current_commands();
    if (commands == VK_NULL_HANDLE || !context.is_rendering()) {
        return commands;
    }
    if (image.layout != settled_layout || image.last_transition_commands == commands) {
        context.finish_rendering();
        return commands;
    }
    return frames[frame_index].begin_upload_commands();
}

VkCommandBuffer VulkanRenderer::upload_commands() {
    if (!start_recording()) {
        return VK_NULL_HANDLE;
    }
    return frames[frame_index].begin_upload_commands();
}

std::uint64_t VulkanRenderer::pending_completion_value() const {
    return submitted_frame_count + 1;
}

std::uint64_t VulkanRenderer::completed_value() const {
    std::uint64_t completed = 0;
    vkGetSemaphoreCounterValue(device->get(), frame_timeline.get(), &completed);
    return completed;
}

bool VulkanRenderer::is_complete(std::uint64_t value) const {
    if (value == 0) {
        return true;
    }
    if (value > submitted_frame_count) {
        return false;
    }
    return completed_value() >= value;
}

void VulkanRenderer::wait_for_completion(std::uint64_t value) {
    if (value == 0) {
        return;
    }
    if (value > submitted_frame_count) {
        flush_commands();
    }
    if (value > submitted_frame_count) {
        return;
    }
    auto const timeline = frame_timeline.get();
    VkSemaphoreWaitInfo const wait = {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO,
        .semaphoreCount = 1,
        .pSemaphores = &timeline,
        .pValues = &value,
    };
    VulkanResult::succeeded(vkWaitSemaphores(device->get(), &wait, UINT64_MAX), "vkWaitSemaphores");
}

void VulkanRenderer::flush_commands() {
    if (!recording) {
        return;
    }
    context.finish_rendering();
    frame_ring.flush_writes();
    auto& frame = frames[frame_index];
    ++submitted_frame_count;
    frame.completion_value = submitted_frame_count;
    VkSemaphoreSubmitInfo const signal = {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = frame_timeline.get(),
        .value = submitted_frame_count,
        .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
    };
    std::array<VkCommandBufferSubmitInfo, 2> command_buffers = {};
    auto const command_buffer_count = frame.end_commands(command_buffers);
    command_stream.submit(queue, std::span(command_buffers.data(), command_buffer_count), {}, std::span(&signal, 1));
    recording = frame.begin_commands();
}

void VulkanRenderer::end_frame() {
    context.finish_rendering();
    frame_ring.flush_writes();
    command_stream.count_frame();
    auto& frame = frames[frame_index];
    recording = false;
    window_image->color.transition(frame.commands, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT);
    auto const commands = std::exchange(frame.commands, VK_NULL_HANDLE);
    std::array<VkCommandBufferSubmitInfo, 2> ended = {};
    auto const ended_count = frame.end_commands(ended);
    ++submitted_frame_count;
    frame.completion_value = submitted_frame_count;
    deletion_queue.seal(submitted_frame_count);
    command_pool_resetter.schedule(frame.command_pool.get(), frame.completion_value);
    command_stream.append_task([renderer = this, frame_slot = frame_index, commands, upload_commands = ended_count != 0 ? ended[0].commandBuffer : VK_NULL_HANDLE,
                           completion_value = frame.completion_value](VolkDeviceTable const& table) {
        renderer->present_on_worker(table, frame_slot, commands, upload_commands, completion_value);
    });
    command_stream.publish();
    command_stream.begin_frame_arena();
    frame_index = (frame_index + 1) % frames.size();
    ++presented_frame_count;
}

void VulkanRenderer::present_on_worker(VolkDeviceTable const& table, std::size_t frame_slot, VkCommandBuffer commands, VkCommandBuffer upload_commands,
                                       std::uint64_t completion_value) {
    auto const image_available = frames[frame_slot].image_available.get();
    std::uint32_t image_index = 0;
    auto const acquired = vkAcquireNextImageKHR(device->get(), swapchain->get(), UINT64_MAX, image_available, VK_NULL_HANDLE, &image_index);
    auto const image_ready = acquired == VK_SUCCESS || acquired == VK_SUBOPTIMAL_KHR;
    if (acquired == VK_SUBOPTIMAL_KHR || acquired == VK_ERROR_OUT_OF_DATE_KHR) {
        command_stream.mark_swapchain_outdated();
    } else if (!image_ready) {
        VulkanResult::succeeded(acquired, "vkAcquireNextImageKHR");
    }
    if (image_ready) {
        auto const& target = swapchain->images[image_index];
        present_pass->record(table, commands, window_image->raw_color_view.get(), target.image, target.view.get(), swapchain->extent);
    }
    VulkanResult::succeeded(table.vkEndCommandBuffer(commands), "vkEndCommandBuffer");
    std::array<VkCommandBufferSubmitInfo, 2> command_buffers = {};
    std::uint32_t command_buffer_count = 0;
    for (auto* const recorded : {upload_commands, commands}) {
        if (recorded == VK_NULL_HANDLE) {
            continue;
        }
        command_buffers[command_buffer_count] = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO, .commandBuffer = recorded};
        ++command_buffer_count;
    }
    VkSemaphoreSubmitInfo const wait = {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .semaphore = image_available,
        .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
    };
    std::array const signals = {
        VkSemaphoreSubmitInfo{
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
            .semaphore = frame_timeline.get(),
            .value = completion_value,
            .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        },
        VkSemaphoreSubmitInfo{
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
            .semaphore = image_ready ? swapchain->images[image_index].render_finished.get() : VK_NULL_HANDLE,
            .stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
        },
    };
    VkSubmitInfo2 const submit = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .waitSemaphoreInfoCount = image_ready ? 1u : 0u,
        .pWaitSemaphoreInfos = &wait,
        .commandBufferInfoCount = command_buffer_count,
        .pCommandBufferInfos = command_buffers.data(),
        .signalSemaphoreInfoCount = image_ready ? 2u : 1u,
        .pSignalSemaphoreInfos = signals.data(),
    };
    if (!VulkanResult::succeeded(queue.submit(submit, VK_NULL_HANDLE), "vkQueueSubmit2") || !image_ready) {
        return;
    }
    auto const swapchain_handle = swapchain->get();
    auto const render_finished = swapchain->images[image_index].render_finished.get();
    VkPresentInfoKHR const present = {
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &render_finished,
        .swapchainCount = 1,
        .pSwapchains = &swapchain_handle,
        .pImageIndices = &image_index,
    };
    auto const presented = queue.present(present);
    if (presented == VK_SUBOPTIMAL_KHR || presented == VK_ERROR_OUT_OF_DATE_KHR) {
        command_stream.mark_swapchain_outdated();
    } else if (presented != VK_SUCCESS) {
        VulkanResult::succeeded(presented, "vkQueuePresentKHR");
    }
}

void VulkanRenderer::log_frame_statistics() {
    command_stream.log_statistics();
}

void VulkanRenderer::get_vector(RendererVector type, float* value) const {
    if (type == RendererVector::window_background_color) {
        std::array const clear_color = {0.0f, 0.0f, 0.0f, 1.0f};
        std::ranges::copy(clear_color, value);
        return;
    }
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

void VulkanRenderer::get_integer(RendererInteger type, std::int32_t* value) const {
    auto const& limits = physical_device->properties.limits;
    switch (type) {
    case RendererInteger::maximum_texture_units:
        *value = static_cast<std::int32_t>(std::min(limits.maxPerStageDescriptorSampledImages, 16u));
        return;
    case RendererInteger::maximum_texture_size:
        *value = static_cast<std::int32_t>(limits.maxImageDimension2D);
        return;
    case RendererInteger::maximum_primitive_count:
        *value = INT32_MAX;
        return;
    case RendererInteger::maximum_cube_map_size:
        *value = static_cast<std::int32_t>(limits.maxImageDimensionCube);
        return;
    case RendererInteger::maximum_array_layers:
        *value = static_cast<std::int32_t>(limits.maxImageArrayLayers);
        return;
    case RendererInteger::maximum_anisotropy:
        *value = static_cast<std::int32_t>(limits.maxSamplerAnisotropy);
        return;
    case RendererInteger::multisample_mode_count:
        *value = static_cast<std::int32_t>(multisample_modes.size());
        return;
    case RendererInteger::multisample_samples: {
        auto const index = *value;
        if (index > 0 && static_cast<std::size_t>(index) < multisample_modes.size()) {
            *value = static_cast<std::int32_t>(multisample_modes[static_cast<std::size_t>(index)]);
            return;
        }
        *value = 1;
        return;
    }
    case RendererInteger::multisample_mode:
        *value = 0;
        return;
    case RendererInteger::maximum_varying_vectors:
        *value = static_cast<std::int32_t>(limits.maxVertexOutputComponents / 4);
        return;
    case RendererInteger::opengl_version:
        *value = 0x450;
        return;
    case RendererInteger::maximum_color_attachments:
        *value = static_cast<std::int32_t>(limits.maxColorAttachments);
        return;
    default:
        Renderer::get_integer(type, value);
        return;
    }
}

bool VulkanRenderer::get_boolean(RendererBoolean type) const {
    switch (type) {
    case RendererBoolean::vulkan:
        return true;
    case RendererBoolean::document_edited:
    case RendererBoolean::opengl:
        return false;
    case RendererBoolean::multisample_textures:
    case RendererBoolean::texture_fetch:
    case RendererBoolean::frame_buffer_objects:
    case RendererBoolean::depth_textures:
    case RendererBoolean::non_power_of_two_textures:
    case RendererBoolean::seamless_cube_maps:
    case RendererBoolean::red_green_textures:
    case RendererBoolean::automatic_mipmaps:
    case RendererBoolean::hardware_shadow_mapping:
    case RendererBoolean::hardware_shadow_mapping_pcf:
    case RendererBoolean::texture_lod_bias:
    case RendererBoolean::polygon_offset:
    case RendererBoolean::depth_buffer_float:
    case RendererBoolean::vertex_buffer_pooling_disabled:
    case RendererBoolean::rgb10a2_render_targets:
    case RendererBoolean::compact_deferred_formats:
    case RendererBoolean::mrt_srgb_write_detection:
    case RendererBoolean::instancing:
        return true;
    case RendererBoolean::bgra_read_preferred:
    case RendererBoolean::bgra_upload_preferred:
    case RendererBoolean::bgr5x1_textures:
    case RendererBoolean::bgr5a1_textures:
    case RendererBoolean::separate_sampler_registers:
    case RendererBoolean::direct3d_9:
    case RendererBoolean::direct3d_11:
    case RendererBoolean::persistent_stream_buffers:
    case RendererBoolean::persistent_pixel_buffers:
        return false;
    case RendererBoolean::s3tc_compression:
        return physical_device->features.textureCompressionBC != VK_FALSE;
    case RendererBoolean::amd_vendor:
        return physical_device->properties.vendorID == 0x1002;
    case RendererBoolean::nvidia_vendor:
        return physical_device->properties.vendorID == 0x10de;
    case RendererBoolean::apple_vendor:
        return physical_device->properties.vendorID == 0x106b;
    default:
        return Renderer::get_boolean(type);
    }
}

void VulkanRenderer::get_name(RendererName type, std::string* name) const {
    if (type == RendererName::full) {
        name->assign("Vulkan ");
        if (physical_device.has_value()) {
            name->append(physical_device->api_version_text());
            name->append(" (").append(physical_device->driver_name).append(" ").append(physical_device->driver_info).append(")");
        }
        return;
    }
    if (type == RendererName::short_name) {
        name->assign("Vulkan");
        return;
    }
    if (type == RendererName::device) {
        name->assign(physical_device.has_value() ? physical_device->name() : std::string());
        return;
    }
    Renderer::get_name(type, name);
}

FrameLatencyMode VulkanRenderer::set_frame_latency_mode(FrameLatencyMode mode) {
    return std::exchange(frame_latency_mode(), mode);
}

void VulkanRenderer::invalidate_render_state_cache() {
    context.reset_bindings();
}

void VulkanRenderer::create_shader_pipelines(JobState& job) {
    for (auto const& cached_shader : shader_cache()) {
        auto const shader = cached_shader.lock();
        if (shader == nullptr) {
            continue;
        }
        for (auto const& pass : shader->setup.passes) {
            auto const* const program = static_cast<VulkanRenderProgram const*>(pass.commands.native_draw.program.get());
            if (program != nullptr) {
                pipeline_cache.prepare(frame_buffer_usage(pass.pass_flags), *program, input_layout_cache.layout(program->input_layout));
            }
        }
    }
    pipeline_cache.finish_prepared(job);
}

bool VulkanRenderer::setup_pass_shader(JobState& job, Material*, UniversalRenderProgram const& universal, RenderPass const& pass, RendererShaderSetup& setup,
                                       void* pass_setup, RenderProgram& commands) {
    VulkanProgramBuilder builder(*this);
    return builder.build(job, universal, pass, setup, *static_cast<ShaderSetupPass const*>(pass_setup), commands);
}

std::shared_ptr<IndexBuffer> VulkanRenderer::create_index_buffer(bool pooled) {
    return std::make_shared<VulkanIndexBuffer>(pooled);
}

std::shared_ptr<VertexBuffer> VulkanRenderer::create_shader_vertex_buffer(VertexFormat const* format, VertexBufferUsage const* usage) {
    auto const usage_flags = *usage;
    return std::make_shared<VulkanVertexBuffer>(format, &usage_flags);
}

IntrusivePointer<RenderPassObject> VulkanRenderer::create_render_pass_object(RenderPassState const& state) {
    return IntrusivePointer<RenderPassObject>(new RenderPassObject(state));
}

IntrusivePointer<FrameBuffer> VulkanRenderer::create_frame_buffer(FrameBufferUsage usage) {
    return IntrusivePointer<FrameBuffer>(new VulkanFrameBuffer(usage));
}

std::shared_ptr<RenderBuffer> VulkanRenderer::create_render_buffer(PixelFormat format, bool srgb, gui::Size const* size, std::uint8_t msaa) {
    return VulkanRenderBuffer::create(*this, format, srgb, size, msaa);
}

std::unique_ptr<ReadColorPixelsCache> VulkanRenderer::create_pixel_buffer_object() {
    return std::make_unique<VulkanReadColorPixelsCache>();
}

OwnedDynamicDraw VulkanRenderer::create_dynamic_draw() {
    return std::make_unique<VulkanDynamicDraw>();
}

std::shared_ptr<Texture> VulkanRenderer::create_texture(std::int32_t side_count, TextureImageLevels const* sides, TextureFlag* flags, std::uint8_t msaa) {
    return VulkanTexture::create(*this, side_count, sides, flags, msaa);
}

std::unique_ptr<OcclusionQuery> VulkanRenderer::create_occlusion_query(QueryType type) {
    if (!device.has_value()) {
        return {};
    }
    auto query = std::make_unique<VulkanOcclusionQuery>(type);
    if (!query->create_queries()) {
        return {};
    }
    return query;
}

}
