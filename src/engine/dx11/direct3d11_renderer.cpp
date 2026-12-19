#include "engine/dx11/direct3d11_renderer.hpp"

#include "engine/allege.hpp"
#include "engine/application_callback_handler.hpp"
#include "engine/color.hpp"
#include "engine/display_mode.hpp"
#include "engine/engine_option.hpp"
#include "engine/dx11/d3d_compiler.hpp"
#include "engine/dx11/direct3d11_dynamic_draw.hpp"
#include "engine/dx11/direct3d11_environment_state_optimizer_callback.hpp"
#include "engine/dx11/direct3d11_frame_buffer.hpp"
#include "engine/dx11/direct3d11_index_buffer.hpp"
#include "engine/dx11/direct3d11_library.hpp"
#include "engine/dx11/direct3d11_occlusion_query.hpp"
#include "engine/dx11/direct3d11_render_buffer.hpp"
#include "engine/dx11/direct3d11_read_color_pixels_cache.hpp"
#include "engine/dx11/direct3d11_result.hpp"
#include "engine/dx11/direct3d11_state_buffer.hpp"
#include "engine/dx11/direct3d11_texture.hpp"
#include "engine/dx11/direct3d11_vertex_buffer.hpp"
#include "engine/dx11/hlsl_low_level_shader_program_code_generator.hpp"
#include "engine/dx11/shared_direct3d11_input_layout.hpp"
#include "engine/engine_textures.hpp"
#include "engine/frame_statistics.hpp"
#include "engine/game_object.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/material_shader.hpp"
#include "engine/matrix_state.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_pass.hpp"
#include "engine/render_pass_object.hpp"
#include "engine/render_program.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/renderer_features.hpp"
#include "engine/renderer_shader_setup.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scene_matrix_state.hpp"
#include "engine/shader_defines.hpp"
#include "engine/shader_program.hpp"
#include "engine/shader_setup_pass.hpp"
#include "engine/shadow.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/texture_binding.hpp"
#include "engine/texture_creation.hpp"
#include "engine/texture_image.hpp"
#include "engine/texture_image_levels.hpp"
#include "engine/text_format.hpp"
#include "engine/universal_render_program.hpp"
#include "engine/vertex_buffer_bind_setup.hpp"
#include "engine/wide_text.hpp"

#include <VersionHelpers.h>

#include <algorithm>
#include <cstring>
#include <iterator>
#include <mutex>
#include <string>
#include <utility>

namespace engine::dx11 {

namespace {
constexpr std::uint32_t DIRECT3D_CONVENTIONS = RendererConventions::texture_origin_upper_left | RendererConventions::depth_range_zero_to_one;
}

Direct3D11Renderer*& Direct3D11Renderer::instance() {
    static Direct3D11Renderer* renderer = nullptr;
    return renderer;
}

std::mutex& Direct3D11Renderer::creation_mutex() {
    static std::mutex mutex;
    return mutex;
}

Direct3D11Renderer::Direct3D11Renderer() : Renderer(&DIRECT3D_CONVENTIONS) {
    ASSERT(instance() == nullptr);
    current_render_target = nullptr;
    instance() = this;
    for (auto& query : frame_latency_queries) {
        query.Reset();
    }
    frame_latency_pending = {};
    frame_latency_index = 0;
    auto& flags = RendererStaticFlags::instance();
    flags.mrt_srgb_write_behaviour = MrtSrgbWriteBehaviour::independent;
    flags.core_profile_context = true;
    bound_blend_state = nullptr;
    context.renderer = this;
}

Direct3D11Renderer::~Direct3D11Renderer() {
    instance() = nullptr;
}

RendererContext* Direct3D11Renderer::get_context(bool* needs_lock) const {
    *needs_lock = head_mounted_display_attached;
    return &context;
}

bool Direct3D11Renderer::renderable_texture_format(ID3D11Device* device, DXGI_FORMAT format, bool blendable) {
    UINT support = 0;
    if (device->CheckFormatSupport(format, &support) < 0) {
        return false;
    }
    auto renderable = (support & D3D11_FORMAT_SUPPORT_RENDER_TARGET) != 0 && (support & D3D11_FORMAT_SUPPORT_TEXTURE2D) != 0;
    if (blendable && (support & D3D11_FORMAT_SUPPORT_BLENDABLE) == 0) {
        renderable = false;
    }
    return renderable;
}

bool Direct3D11Renderer::depth_stencil_texture_format(ID3D11Device* device, DXGI_FORMAT format) {
    UINT support = 0;
    if (device->CheckFormatSupport(format, &support) < 0) {
        return false;
    }
    return (support & D3D11_FORMAT_SUPPORT_TEXTURE2D) != 0 && (support & D3D11_FORMAT_SUPPORT_DEPTH_STENCIL) != 0;
}

void Direct3D11Renderer::detect_adapter() {
    nvidia_adapter = false;
    amd_adapter = false;
    intel_adapter = false;
    Microsoft::WRL::ComPtr<IDXGIDevice> interface_device;
    if (device.As(&interface_device) != S_OK) {
        return;
    }
    Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
    if (interface_device->GetAdapter(adapter.GetAddressOf()) != S_OK) {
        return;
    }
    DXGI_ADAPTER_DESC description = {};
    adapter->GetDesc(&description);
    adapter_name = utf8_from_wide(std::wstring(description.Description));
    leveled_log()(LogLevel::detail, "%s\n", "Adapter:");
    log_detail("  %s\n", adapter_name.c_str());
    log_detail("  Dedicated Video Memory: %zu\n", description.DedicatedVideoMemory);
    log_detail("  Dedicated System Memory: %zu\n", description.DedicatedSystemMemory);
    log_detail("  Shared System Memory: %zu\n", description.SharedSystemMemory);
    log_detail("  VendorId: 0x%X\n", description.VendorId);
    log_detail("  DeviceId: 0x%X\n", description.DeviceId);
    log_detail("  SubSysId: 0x%X\n", description.SubSysId);
    log_detail("  Revision: 0x%X\n", description.Revision);
    if (description.VendorId == 0x10de) {
        nvidia_adapter = true;
        leveled_log()(LogLevel::detail, "%s\n", "NVIDIA graphics adapter detected");
    } else if (description.VendorId == 0x1002 || description.VendorId == 0x1022) {
        amd_adapter = true;
        leveled_log()(LogLevel::detail, "%s\n", "AMD/ATI graphics adapter detected");
    } else if (description.VendorId == 0x8086) {
        intel_adapter = true;
        leveled_log()(LogLevel::detail, "%s\n", "INTEL graphics adapter detected");
    }
}

bool Direct3D11Renderer::init(RendererFeatures const* features, VirtualRealityDevice* display) {
    RendererContextLock const context_lock(this);
    current_render_target = nullptr;
    frame_latency_mode() = FrameLatencyMode::none;
    frame_latency_index = 0;
    requested_back_buffer_size = {};
    requested_resize_type = 0;
    clear_color = 0;
    feature_level = {};
    bgra_supported = false;
    blend_states.clear();
    invalidate_pipeline_bindings();
    auto& library = Direct3D11Library::instance();
    library.load();
    if (library.d3d11_module == nullptr || !D3DCompiler::instance().loaded || library.dxgi_module == nullptr) {
        log_error("FATAL ERROR: %s\n", "DirectX 11 not available");
        deinit();
        return false;
    }
    platform_initialized = true;
    leveled_log()(LogLevel::detail, "%s\n", "Trying BGRA support");
    leveled_log()(LogLevel::detail, "%s\n", "Create device...");
    device.Reset();
    device_context.Reset();
    auto bgra_requested = true;
    auto result = library.create_device(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
                                        D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_PREVENT_ALTERING_LAYER_SETTINGS_FROM_REGISTRY,
                                        Direct3D11Library::FEATURE_LEVELS, static_cast<UINT>(std::size(Direct3D11Library::FEATURE_LEVELS)), D3D11_SDK_VERSION,
                                        device.GetAddressOf(), &feature_level, device_context.GetAddressOf());
    if (result != S_OK) {
        leveled_log()(LogLevel::detail, "%s\n", "B8G8R8A8 might not be supported. Try again without it...");
        device.Reset();
        device_context.Reset();
        result = library.create_device(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_PREVENT_ALTERING_LAYER_SETTINGS_FROM_REGISTRY,
                                       Direct3D11Library::FEATURE_LEVELS, static_cast<UINT>(std::size(Direct3D11Library::FEATURE_LEVELS)), D3D11_SDK_VERSION,
                                       device.GetAddressOf(), &feature_level, device_context.GetAddressOf());
        if (result != S_OK) {
            leveled_log()(LogLevel::error, "%s\n", "Cannot create D3D11 device.");
            leveled_log()(LogLevel::error, "%s\n", "Installing the latest graphics drivers may help.");
            Direct3D11Result::log_error(nullptr, result);
            deinit();
            return false;
        }
        bgra_requested = false;
    }
    context.device_context = device_context;
    leveled_log()(LogLevel::detail, "%s\n", "RenderTargets with blending:");
    if (renderable_texture_format(device.Get(), DXGI_FORMAT_R10G10B10A2_UNORM, true)) {
        leveled_log()(LogLevel::detail, "%s\n", "  DXGI_FORMAT_R10G10B10A2_UNORM");
    }
    if (renderable_texture_format(device.Get(), DXGI_FORMAT_R16G16B16A16_FLOAT, true)) {
        leveled_log()(LogLevel::detail, "%s\n", "  DXGI_FORMAT_R16G16B16A16_FLOAT");
    }
    if (renderable_texture_format(device.Get(), DXGI_FORMAT_R16G16_FLOAT, true)) {
        leveled_log()(LogLevel::detail, "%s\n", "  DXGI_FORMAT_R16G16_FLOAT");
    }
    if (renderable_texture_format(device.Get(), DXGI_FORMAT_R16_FLOAT, true)) {
        leveled_log()(LogLevel::detail, "%s\n", "  DXGI_FORMAT_R16_FLOAT");
    }
    if (renderable_texture_format(device.Get(), DXGI_FORMAT_R32G32B32A32_FLOAT, true)) {
        leveled_log()(LogLevel::detail, "%s\n", "  DXGI_FORMAT_R32G32B32A32_FLOAT");
    }
    if (renderable_texture_format(device.Get(), DXGI_FORMAT_R32G32_FLOAT, true)) {
        leveled_log()(LogLevel::detail, "%s\n", "  DXGI_FORMAT_R32G32_FLOAT");
    }
    if (renderable_texture_format(device.Get(), DXGI_FORMAT_R32_FLOAT, true)) {
        leveled_log()(LogLevel::detail, "%s\n", "  DXGI_FORMAT_R32_FLOAT");
    }
    leveled_log()(LogLevel::detail, "%s\n", "Depth/Stencil formats with texturing:");
    if (depth_stencil_texture_format(device.Get(), DXGI_FORMAT_D24_UNORM_S8_UINT)) {
        leveled_log()(LogLevel::detail, "%s\n", "  DXGI_FORMAT_D24_UNORM_S8_UINT");
    }
    if (depth_stencil_texture_format(device.Get(), DXGI_FORMAT_D16_UNORM)) {
        leveled_log()(LogLevel::detail, "%s\n", "  DXGI_FORMAT_D16_UNORM");
    }
    if (depth_stencil_texture_format(device.Get(), DXGI_FORMAT_D32_FLOAT)) {
        leveled_log()(LogLevel::detail, "%s\n", "  DXGI_FORMAT_D32_FLOAT");
    }
    if (depth_stencil_texture_format(device.Get(), DXGI_FORMAT_D32_FLOAT_S8X24_UINT)) {
        leveled_log()(LogLevel::detail, "%s\n", "  DXGI_FORMAT_D32_FLOAT_S8X24_UINT");
    }
    if (bgra_requested) {
        UINT support = 0;
        if (device->CheckFormatSupport(DXGI_FORMAT_B8G8R8A8_UNORM, &support) == S_OK) {
            auto const texture = (support & D3D11_FORMAT_SUPPORT_TEXTURE2D) != 0;
            if (texture) {
                leveled_log()(LogLevel::detail, "%s\n", "B8G8R8A8 supported as texture");
            }
            auto const render_target = (support & D3D11_FORMAT_SUPPORT_RENDER_TARGET) != 0;
            if (render_target) {
                leveled_log()(LogLevel::detail, "%s\n", "B8G8R8A8 supported as render target");
            }
            if ((support & D3D11_FORMAT_SUPPORT_MULTISAMPLE_RENDERTARGET) != 0) {
                leveled_log()(LogLevel::detail, "%s\n", "B8G8R8A8 supported as multisample render target");
                if (render_target && texture) {
                    bgra_supported = true;
                    leveled_log()(LogLevel::detail, "%s\n", "Using B8G8R8A8");
                }
            }
        }
        if (!bgra_supported) {
            leveled_log()(LogLevel::detail, "%s\n", "B8G8R8A8 not fully supported");
        }
    }
    detect_adapter();
    dxgi_device.Reset();
    device.As(&dxgi_device);
    if (dxgi_device != nullptr) {
        leveled_log()(LogLevel::detail, "%s\n", "DXGI1 Device queried!");
    }
    auto const feature_bits = features->bits;
    if (((feature_bits >> 2) & 1) != 0) {
        leveled_log()(LogLevel::detail, "%s\n", "Skipping multi GPU detection");
    }
    alternate_frame_rendering_frame = 0;
    alternate_frame_rendering_gpu_count = 1;
    alternate_frame_rendering = false;
    if (((feature_bits >> 1) & 1) != 0) {
        alternate_frame_rendering = true;
        alternate_frame_rendering_gpu_count = 2;
        log_notice("Enabling multi GPU optimizations for %d GPUs.\n", alternate_frame_rendering_gpu_count);
    }
    device1.Reset();
    device_context1.Reset();
    direct3d11_1_options = 0;
    if (device.As(&device1) >= 0 && device1 != nullptr) {
        direct3d11_1_options = 1;
        if (device_context.As(&device_context1) >= 0 && device_context1 != nullptr) {
            direct3d11_1_options |= 2;
            D3D11_FEATURE_DATA_D3D11_OPTIONS options = {};
            if (device1->CheckFeatureSupport(D3D11_FEATURE_D3D11_OPTIONS, &options, sizeof(options)) == S_OK) {
                if (options.DiscardAPIsSeenByDriver != FALSE) {
                    direct3d11_1_options |= 4;
                }
                if (options.ConstantBufferOffsetting != FALSE) {
                    direct3d11_1_options |= 8;
                }
            }
        }
    }
    log_detail("D3D11.1 avail: %d\n", direct3d11_1_options);
    discard_seen_by_driver = ((direct3d11_1_options >> 2) & 1) != 0;
    constant_buffer_offsetting = ((direct3d11_1_options >> 3) & 1) != 0;
    log_detail("D3D11.1 discard seen by driver: %d\n", static_cast<int>(discard_seen_by_driver));
    log_detail("D3D11.1 constant buffer offsetting: %d\n", static_cast<int>(constant_buffer_offsetting));
    log_detail("Feature level: %s (Code: 0x%x)\n", Direct3D11Result::feature_level_name(feature_level).c_str(), static_cast<int>(feature_level));
    if (feature_level >= D3D_FEATURE_LEVEL_10_0) {
        maximum_primitive_count = UINT32_MAX;
        maximum_texture_size = feature_level >= D3D_FEATURE_LEVEL_11_0 ? 0x4000 : 0x2000;
        maximum_cube_map_size = maximum_texture_size;
        maximum_anisotropy = 0x10;
    } else if (feature_level >= D3D_FEATURE_LEVEL_9_3) {
        maximum_primitive_count = 0xfffff;
        maximum_texture_size = 0x1000;
        maximum_cube_map_size = 0x1000;
        maximum_anisotropy = 0x10;
    } else if (feature_level >= D3D_FEATURE_LEVEL_9_2) {
        maximum_primitive_count = 0xfffff;
        maximum_texture_size = 0x800;
        maximum_cube_map_size = 0x200;
        maximum_anisotropy = 0x10;
    } else if (feature_level >= D3D_FEATURE_LEVEL_9_1) {
        maximum_primitive_count = 0xffff;
        maximum_texture_size = 0x800;
        maximum_cube_map_size = 0x200;
        maximum_anisotropy = 2;
    } else {
        maximum_primitive_count = 0;
        maximum_texture_size = 0;
        maximum_cube_map_size = 0;
        maximum_anisotropy = 0;
    }
    if (feature_level < Direct3D11Library::REQUIRED_FEATURE_LEVEL) {
        log_error("FATAL ERROR: %s\n", "At least Direct3D Feature Level 10.1 required");
        deinit();
        return false;
    }
    return Renderer::init(features, display);
}

void Direct3D11Renderer::deinit() {
    RendererContextLock const context_lock(this);
    Renderer::deinit();
    if (device_context != nullptr) {
        leveled_log()(LogLevel::detail, "%s\n", "Context ClearState");
        device_context->ClearState();
        leveled_log()(LogLevel::detail, "%s\n", "Context Flush");
        device_context->Flush();
        leveled_log()(LogLevel::detail, "%s\n", "Release Context");
        context.device_context.Reset();
        device_context.Reset();
    }
    if (device1 != nullptr || device_context1 != nullptr) {
        leveled_log()(LogLevel::detail, "%s\n", "Deinit D3D11.1");
        device_context1.Reset();
        device1.Reset();
    }
    if (dxgi_device != nullptr) {
        leveled_log()(LogLevel::detail, "%s\n", "Release DXGI1 Device");
        dxgi_device.Reset();
    }
    if (device != nullptr) {
        leveled_log()(LogLevel::detail, "%s\n", "Release Device");
        if (auto const remaining = device.Reset(); remaining != 0) {
            log_detail("Device RetainCount: %d\n", static_cast<int>(remaining + 1));
        }
    }
    Sleep(500);
    platform_initialized = false;
}

bool Direct3D11Renderer::can_create_window() const {
    if (window_created) {
        log_error("FATAL ERROR: %s\n", "already created!!");
        return false;
    }
    if (device == nullptr || !platform_initialized) {
        log_error("FATAL ERROR: %s\n", "not init'd!!");
        return false;
    }
    return true;
}

void Direct3D11Renderer::reset_render_states() {
    alternate_frame_rendering_frame = 0;
    windowed_back_buffer_size = {};
    swap_chain_transition_active = false;
    invalidate_pipeline_bindings();
    multisample_mode = 0;
    state_flags = 0;
    depth_stencil_key = {};
    rasterizer_key = {.depth_bias = 0, .slope_scaled_depth_bias = 0, .culling_disabled = false, .front_counter_clockwise = true, .multisample = true};
    requested_back_buffer_size = {};
    back_buffer_size() = {};
    requested_resize_type = 0;
    default_depth_buffer = false;
    stencil_reference = 0;
    polygon_offset_bias = 0;
    polygon_offset_slope = 0;
    concurrent_creates = false;
    discard_seen_by_driver = false;
    constant_buffer_offsetting = false;
}

void Direct3D11Renderer::factory_of_device(Microsoft::WRL::ComPtr<IDXGIFactory>& factory) const {
    factory.Reset();
    Microsoft::WRL::ComPtr<IDXGIDevice> interface_device;
    if (device == nullptr || device.As(&interface_device) < 0) {
        return;
    }
    Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
    interface_device->GetAdapter(adapter.GetAddressOf());
    if (adapter != nullptr) {
        adapter->GetParent(IID_PPV_ARGS(factory.GetAddressOf()));
    }
}

void Direct3D11Renderer::enumerate_multisample_modes() {
    leveled_log()(LogLevel::detail, "%s\n", "MultiSample types:");
    multisample_modes.clear();
    multisample_modes.push_back({.Count = 1, .Quality = 0});
    for (UINT samples = 2; samples < 0x20; ++samples) {
        UINT color_levels = 0;
        UINT depth_levels = 0;
        auto const format = bgra_supported ? DXGI_FORMAT_B8G8R8A8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;
        auto const color_result = device->CheckMultisampleQualityLevels(format, samples, &color_levels);
        auto const depth_result = device->CheckMultisampleQualityLevels(DXGI_FORMAT_D24_UNORM_S8_UINT, samples, &depth_levels);
        if (color_result != S_OK || depth_result != S_OK) {
            continue;
        }
        auto const levels = std::min(color_levels, depth_levels);
        if (levels == 0) {
            continue;
        }
        multisample_modes.push_back({.Count = samples, .Quality = static_cast<UINT>(D3D11_STANDARD_MULTISAMPLE_PATTERN)});
        log_detail("  MSAA %dX with %d quality levels\n", samples, levels);
    }
}

DXGI_SAMPLE_DESC Direct3D11Renderer::multisample_description(std::uint8_t* quality) const {
    if (*quality < multisample_modes.size()) {
        return multisample_modes[*quality];
    }
    *quality = 0;
    return {.Count = 1, .Quality = 0};
}

UINT Direct3D11Renderer::buffer_count(bool exclusive, bool vertical_sync_enabled) const {
    if (tearing_supported) {
        if (!exclusive) {
            return 3;
        }
        return vertical_sync_enabled ? 3 : 2;
    }
    if (exclusive) {
        return vertical_sync_enabled ? 3 : 2;
    }
    return vertical_sync_enabled ? 2 : 1;
}

void Direct3D11Renderer::fill_swap_chain_flags(bool exclusive, bool vertical_sync_enabled) {
    if (!exclusive && tearing_supported) {
        swap_chain_description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        swap_chain_description.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
        leveled_log()(LogLevel::system, "%s\n", "Using DXGI_SWAP_EFFECT_FLIP_DISCARD");
        flip_model = true;
    } else {
        swap_chain_description.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        swap_chain_description.Flags = 0;
        flip_model = false;
    }
    swap_chain_description.Flags &= ~static_cast<UINT>(DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH);
    swap_chain_description.Windowed = TRUE;
    swap_chain_description.BufferCount = buffer_count(exclusive, vertical_sync_enabled);
    swap_chain_description.BufferDesc.Format = flip_model ? back_buffer_format : (bgra_supported ? DXGI_FORMAT_B8G8R8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM_SRGB);
}

void Direct3D11Renderer::create_render_target_view() {
    Microsoft::WRL::ComPtr<ID3D11Texture2D> back_buffer;
    Direct3D11Result::check(device.Get(), swap_chain->GetBuffer(0, IID_PPV_ARGS(back_buffer.GetAddressOf())),
                            "Cannot get buffer");
    auto const format = bgra_supported ? DXGI_FORMAT_B8G8R8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    D3D11_TEXTURE2D_DESC window_description = {};
    back_buffer->GetDesc(&window_description);
    window_description.Format = format;
    window_description.Usage = D3D11_USAGE_DEFAULT;
    window_description.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    window_description.CPUAccessFlags = 0;
    window_description.MiscFlags = 0;
    window_texture.Reset();
    HRESULT result = S_OK;
    {
        std::scoped_lock const creation_lock(creation_mutex());
        result = device->CreateTexture2D(&window_description, nullptr, window_texture.GetAddressOf());
    }
    Direct3D11Result::check(device.Get(), result, "Cannot create window texture");
    D3D11_RENDER_TARGET_VIEW_DESC const description = {
        .Format = format,
        .ViewDimension = swap_chain_description.SampleDesc.Count > 1 ? D3D11_RTV_DIMENSION_TEXTURE2DMS : D3D11_RTV_DIMENSION_TEXTURE2D,
    };
    default_render_target_view.Reset();
    {
        std::scoped_lock const creation_lock(creation_mutex());
        result = device->CreateRenderTargetView(window_texture.Get(), &description, default_render_target_view.GetAddressOf());
    }
    Direct3D11Result::check(device.Get(), result, "Cannot create render target view");
}

void Direct3D11Renderer::copy_window_to_back_buffer() {
    if (window_texture == nullptr) {
        return;
    }
    Microsoft::WRL::ComPtr<ID3D11Texture2D> back_buffer;
    if (swap_chain->GetBuffer(0, IID_PPV_ARGS(back_buffer.GetAddressOf())) < 0 || back_buffer == nullptr) {
        return;
    }
    device_context->CopyResource(back_buffer.Get(), window_texture.Get());
}

void Direct3D11Renderer::create_default_depth_buffer(BackBufferSize const* size, DXGI_SAMPLE_DESC const& samples) {
    D3D11_TEXTURE2D_DESC const description = {
        .Width = static_cast<UINT>(size->width),
        .Height = static_cast<UINT>(size->height),
        .MipLevels = 1,
        .ArraySize = 1,
        .Format = DXGI_FORMAT_D24_UNORM_S8_UINT,
        .SampleDesc = samples,
        .Usage = D3D11_USAGE_DEFAULT,
        .BindFlags = D3D11_BIND_DEPTH_STENCIL,
        .CPUAccessFlags = 0,
        .MiscFlags = 0,
    };
    default_depth_stencil_buffer.Reset();
    HRESULT result = S_OK;
    {
        std::scoped_lock const creation_lock(creation_mutex());
        result = device->CreateTexture2D(&description, nullptr, default_depth_stencil_buffer.GetAddressOf());
    }
    Direct3D11Result::check(device.Get(), result, "Cannot create depth buffer");
    depth_stencil_bits(description.Format, &default_depth_bits, &default_stencil_bits);
    D3D11_DEPTH_STENCIL_VIEW_DESC const view = {
        .Format = description.Format,
        .ViewDimension = samples.Count < 2 ? D3D11_DSV_DIMENSION_TEXTURE2D : D3D11_DSV_DIMENSION_TEXTURE2DMS,
        .Flags = 0,
    };
    default_depth_stencil_view.Reset();
    {
        std::scoped_lock const creation_lock(creation_mutex());
        result = device->CreateDepthStencilView(default_depth_stencil_buffer.Get(), &view, default_depth_stencil_view.GetAddressOf());
    }
    Direct3D11Result::check(device.Get(), result, "Cannot create depth stencil view");
}

bool Direct3D11Renderer::create_swap_chain(HWND window, BackBufferSize const* window_size, bool vertical_sync_requested, bool depth_buffer,
                                           std::uint8_t multisample_quality) {
    window_handle = window;
    auto const mode = window_fullscreen_mode();
    auto& size = back_buffer_size();
    size = {.width = std::max(window_size->width, 1), .height = std::max(window_size->height, 1)};
    windowed_back_buffer_size = size;
    vertical_sync = vertical_sync_requested;
    enumerate_multisample_modes();
    Microsoft::WRL::ComPtr<IDXGIFactory> factory;
    factory_of_device(factory);
    if (factory == nullptr) {
        leveled_log()(LogLevel::error, "%s\n", "Cannot get factory");
        return false;
    }
    swap_chain_description = {};
    tearing_supported = false;
    if (IsWindows10OrGreater() && multisample_quality == 0 && Direct3D11Library::instance().allows_tearing()) {
        tearing_supported = true;
    }
    back_buffer_format = bgra_supported ? DXGI_FORMAT_B8G8R8A8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;
    if (mode == FullscreenMode::native) {
        swap_chain_description.BufferDesc.Width = static_cast<UINT>(size.width);
        swap_chain_description.BufferDesc.Height = static_cast<UINT>(size.height);
    }
    swap_chain_description.BufferDesc.RefreshRate = {.Numerator = 0, .Denominator = 1};
    swap_chain_description.BufferDesc.Format = back_buffer_format;
    swap_chain_description.SampleDesc = {.Count = 1, .Quality = 0};
    swap_chain_description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swap_chain_description.OutputWindow = window;
    if (multisample_quality >= 1 && multisample_quality <= 0xfe) {
        swap_chain_description.SampleDesc = multisample_description(&multisample_quality);
    }
    multisample_mode = multisample_quality;
    fill_swap_chain_flags(false, vertical_sync);
    auto result = factory->CreateSwapChain(device.Get(), &swap_chain_description, swap_chain.ReleaseAndGetAddressOf());
    if (result < 0) {
        leveled_log()(LogLevel::error, "%s\n", "Cannot create swap chain");
        Direct3D11Result::log_error(device.Get(), result);
        return false;
    }
    leveled_log()(LogLevel::detail, "%s\n", "MakeWindowAssociation(hwnd, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER)");
    factory->MakeWindowAssociation(window, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER);
    create_render_target_view();
    if (depth_buffer) {
        default_depth_buffer = true;
        create_default_depth_buffer(&size, swap_chain_description.SampleDesc);
    }
    for (std::size_t index = 0; index < DYNAMIC_INDEX_BUFFER_COUNT; ++index) {
        dynamic_index_buffer_positions[index] = 0;
        D3D11_BUFFER_DESC const description = {
            .ByteWidth = DYNAMIC_INDEX_BUFFER_BYTES,
            .Usage = D3D11_USAGE_DYNAMIC,
            .BindFlags = D3D11_BIND_INDEX_BUFFER,
            .CPUAccessFlags = D3D11_CPU_ACCESS_WRITE,
            .MiscFlags = 0,
            .StructureByteStride = 0,
        };
        {
            std::scoped_lock const creation_lock(creation_mutex());
            result = device->CreateBuffer(&description, nullptr, dynamic_index_buffers[index].ReleaseAndGetAddressOf());
        }
        Direct3D11Result::check(device.Get(), result, nullptr);
    }
    dynamic_index_buffer_index = 0;
    D3D11_BUFFER_DESC const generated_description = {
        .ByteWidth = GENERATED_INDEX_BUFFER_BYTES,
        .Usage = D3D11_USAGE_DYNAMIC,
        .BindFlags = D3D11_BIND_INDEX_BUFFER,
        .CPUAccessFlags = D3D11_CPU_ACCESS_WRITE,
        .MiscFlags = 0,
        .StructureByteStride = 0,
    };
    {
        std::scoped_lock const creation_lock(creation_mutex());
        result = device->CreateBuffer(&generated_description, nullptr, generated_index_buffer.ReleaseAndGetAddressOf());
    }
    Direct3D11Result::check(device.Get(), result, "Cannot create index buffer");
    D3D11_BUFFER_DESC const instance_description = {
        .ByteWidth = INSTANCE_VERTEX_BUFFER_BYTES,
        .Usage = D3D11_USAGE_DYNAMIC,
        .BindFlags = D3D11_BIND_VERTEX_BUFFER,
        .CPUAccessFlags = D3D11_CPU_ACCESS_WRITE,
        .MiscFlags = 0,
        .StructureByteStride = 0,
    };
    {
        std::scoped_lock const creation_lock(creation_mutex());
        result = device->CreateBuffer(&instance_description, nullptr, instance_vertex_buffer.ReleaseAndGetAddressOf());
    }
    if (result < 0) {
        Direct3D11Result::check(device.Get(), result, "Cannot create instance vertex buffer");
    } else {
        D3D11_MAPPED_SUBRESOURCE mapped = {};
        Direct3D11Result::check(device.Get(), device_context->Map(instance_vertex_buffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped),
                                "Cannot map vertex buffer");
        std::memset(mapped.pData, 0, INSTANCE_VERTEX_BUFFER_BYTES);
        device_context->Unmap(instance_vertex_buffer.Get(), 0);
        instance_vertex_position = 0;
        if (bound_vertex_buffers[1] != instance_vertex_buffer.Get()) {
            bound_vertex_buffers[1] = instance_vertex_buffer.Get();
            UINT const stride = INSTANCE_VERTEX_STRIDE;
            UINT const offset = 0;
            auto* const buffer = instance_vertex_buffer.Get();
            device_context->IASetVertexBuffers(1, 1, &buffer, &stride, &offset);
        }
    }
    create_device_objects();
    auto* const constant_buffer = state_constant_buffer.Get();
    device_context->VSSetConstantBuffers(0, 1, &constant_buffer);
    device_context->PSSetConstantBuffers(0, 1, &constant_buffer);
    ASSERT(default_render_target_view != nullptr);
    if (depth_buffer) {
        ASSERT(default_depth_stencil_view != nullptr);
        ASSERT(default_depth_stencil_buffer != nullptr);
    }
    auto* const render_target_view = default_render_target_view.Get();
    device_context->OMSetRenderTargets(1, &render_target_view, nullptr);
    bound_blend_state = nullptr;
    depth_stencil_dirty = true;
    front_face_clockwise() = false;
    rasterizer_dirty = false;
    apply_rasterizer_state();
    if (depth_stencil_dirty) {
        depth_stencil_dirty = false;
        apply_depth_stencil_state();
    }
    viewport_cache() = {.x = 0, .y = 0, .width = size.width, .height = size.height};
    viewport = {.TopLeftX = 0,
                .TopLeftY = 0,
                .Width = static_cast<float>(size.width),
                .Height = static_cast<float>(size.height),
                .MinDepth = 0,
                .MaxDepth = 1.0f};
    device_context->RSSetViewports(1, &viewport);
    D3D11_FEATURE_DATA_THREADING threading = {};
    if (device->CheckFeatureSupport(D3D11_FEATURE_THREADING, &threading, sizeof(threading)) == S_OK) {
        concurrent_creates = threading.DriverConcurrentCreates != FALSE;
        if (concurrent_creates) {
            leveled_log()(LogLevel::detail, "%s\n", "Concurrent creates available");
        }
    }
    return true;
}

void Direct3D11Renderer::finish_window_creation(BackBufferSize const* window_size) {
    window_created = true;
    initialize_device_state(window_size, &back_buffer_size());
}

void Direct3D11Renderer::create_event_query(Microsoft::WRL::ComPtr<ID3D11Query>& query) const {
    query.Reset();
    if (device == nullptr) {
        return;
    }
    D3D11_QUERY_DESC const description = {.Query = D3D11_QUERY_EVENT, .MiscFlags = 0};
    HRESULT result = S_OK;
    {
        std::scoped_lock const creation_lock(creation_mutex());
        result = device->CreateQuery(&description, query.GetAddressOf());
    }
    Direct3D11Result::check(device.Get(), result, "Cannot create event query");
}

void Direct3D11Renderer::create_device_objects() {
    RendererContextLock const context_lock(this);
    bound_vertex_constant_buffer = nullptr;
    bound_blend_state = nullptr;
    for (auto& query : frame_latency_queries) {
        create_event_query(query);
    }
    frame_latency_index = 0;
    D3D11_SAMPLER_DESC sampler = {
        .Filter = D3D11_FILTER_MIN_MAG_MIP_POINT,
        .AddressU = D3D11_TEXTURE_ADDRESS_CLAMP,
        .AddressV = D3D11_TEXTURE_ADDRESS_CLAMP,
        .AddressW = D3D11_TEXTURE_ADDRESS_CLAMP,
        .MipLODBias = 0,
        .MaxAnisotropy = 1,
        .ComparisonFunc = D3D11_COMPARISON_NEVER,
        .BorderColor = {},
        .MinLOD = 0,
        .MaxLOD = D3D11_FLOAT32_MAX,
    };
    HRESULT result = S_OK;
    {
        std::scoped_lock const creation_lock(creation_mutex());
        result = device->CreateSamplerState(&sampler, point_clamp_sampler.ReleaseAndGetAddressOf());
    }
    Direct3D11Result::check(device.Get(), result, "Cannot create sampler state");
    sampler.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    {
        std::scoped_lock const creation_lock(creation_mutex());
        result = device->CreateSamplerState(&sampler, linear_clamp_sampler.ReleaseAndGetAddressOf());
    }
    Direct3D11Result::check(device.Get(), result, "Cannot create sampler state");
    char const* const quad_source =
        "struct VertexInput { float4 pos:POSITION; float4 tc:TEXCOORD0; };\n"
        "struct PixelInput { float4 pos:SV_POSITION; float4 tc:TEXCOORD0; };\n"
        "SamplerState samp:register(s0);\n"
        "Texture2D tex:register(t0);\n"
        "PixelInput vs(VertexInput input)\n"
        "{\n"
        "  PixelInput output;\n"
        "  output.pos = input.pos;\n"
        "  output.tc = input.tc;\n"
        "  return output;\n"
        "}\n"
        "float4 pstex(PixelInput input) : SV_TARGET\n"
        "{\n"
        "  return tex.Sample(samp, input.tc.xy);\n"
        "}\n"
        "float4 psblack(PixelInput input) : SV_TARGET\n"
        "{\n"
        "  return float4(0,0,0,1);\n"
        "}\n";
    auto const source_length = std::strlen(quad_source);
    auto const& compiler = D3DCompiler::instance();
    Microsoft::WRL::ComPtr<ID3DBlob> vertex_code;
    Microsoft::WRL::ComPtr<ID3DBlob> vertex_errors;
    result = compiler.compile(quad_source, source_length, "VertexShader.shader", nullptr, nullptr, "vs", "vs_4_0", 0, 0, vertex_code.GetAddressOf(),
                              vertex_errors.GetAddressOf());
    Direct3D11Result::check(device.Get(), result, "renderQuad: Cannot compile vertex shader");
    {
        std::scoped_lock const creation_lock(creation_mutex());
        result = device->CreateVertexShader(vertex_code->GetBufferPointer(), vertex_code->GetBufferSize(), nullptr,
                                            quad_vertex_shader.ReleaseAndGetAddressOf());
    }
    Direct3D11Result::check(device.Get(), result, "renderQuad: Cannot create vertex shader");
    auto const create_pixel_shader = [&](char const* entry, Microsoft::WRL::ComPtr<ID3D11PixelShader>& shader, char const* compile_error,
                                         char const* create_error) {
        Microsoft::WRL::ComPtr<ID3DBlob> code;
        Microsoft::WRL::ComPtr<ID3DBlob> errors;
        auto pixel_result =
            compiler.compile(quad_source, source_length, "PixelShader.shader", nullptr, nullptr, entry, "ps_4_0", 0, 0, code.GetAddressOf(), errors.GetAddressOf());
        Direct3D11Result::check(device.Get(), pixel_result, compile_error);
        {
            std::scoped_lock const creation_lock(creation_mutex());
            pixel_result = device->CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, shader.ReleaseAndGetAddressOf());
        }
        Direct3D11Result::check(device.Get(), pixel_result, create_error);
    };
    create_pixel_shader("pstex", quad_texture_pixel_shader, "renderQuad: Cannot compile pixel shader\n", "renderQuad: Cannot create pixel shader");
    create_pixel_shader("psblack", quad_black_pixel_shader, "renderQuadBlack: Cannot compile pixel shader\n", "renderQuadBlack: Cannot create pixel shader");
    std::array<D3D11_INPUT_ELEMENT_DESC, 2> const elements = {{
        {.SemanticName = "POSITION",
         .SemanticIndex = 0,
         .Format = DXGI_FORMAT_R32G32B32_FLOAT,
         .InputSlot = 0,
         .AlignedByteOffset = 0,
         .InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA,
         .InstanceDataStepRate = 0},
        {.SemanticName = "TEXCOORD",
         .SemanticIndex = 0,
         .Format = DXGI_FORMAT_R32G32_FLOAT,
         .InputSlot = 0,
         .AlignedByteOffset = 0xc,
         .InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA,
         .InstanceDataStepRate = 0},
    }};
    {
        std::scoped_lock const creation_lock(creation_mutex());
        result = device->CreateInputLayout(elements.data(), static_cast<UINT>(elements.size()), vertex_code->GetBufferPointer(), vertex_code->GetBufferSize(),
                                           quad_input_layout.ReleaseAndGetAddressOf());
    }
    Direct3D11Result::check(device.Get(), result, "renderQuad: Cannot create input layout\n");
    D3D11_BUFFER_DESC const quad_description = {
        .ByteWidth = QUAD_VERTEX_BUFFER_BYTES,
        .Usage = D3D11_USAGE_DYNAMIC,
        .BindFlags = D3D11_BIND_VERTEX_BUFFER,
        .CPUAccessFlags = D3D11_CPU_ACCESS_WRITE,
        .MiscFlags = 0,
        .StructureByteStride = 0,
    };
    if (quad_vertex_buffer != nullptr) {
        unbind_vertex_buffer(quad_vertex_buffer.Get());
        quad_vertex_buffer.Reset();
    }
    {
        std::scoped_lock const creation_lock(creation_mutex());
        result = device->CreateBuffer(&quad_description, nullptr, quad_vertex_buffer.GetAddressOf());
    }
    Direct3D11Result::check(device.Get(), result, "renderQuad: Cannot create vertex buffer");
    quad_blend_state.reset();
    quad_blend_state = Direct3D11BlendStateSingleton::obtain(Direct3D11BlendStateSingleton::Description{});
    D3D11_BUFFER_DESC const state_description = {
        .ByteWidth = sizeof(Direct3D11StateBuffer),
        .Usage = D3D11_USAGE_DYNAMIC,
        .BindFlags = D3D11_BIND_CONSTANT_BUFFER,
        .CPUAccessFlags = D3D11_CPU_ACCESS_WRITE,
        .MiscFlags = 0,
        .StructureByteStride = 0,
    };
    {
        std::scoped_lock const creation_lock(creation_mutex());
        result = device->CreateBuffer(&state_description, nullptr, state_constant_buffer.ReleaseAndGetAddressOf());
    }
    Direct3D11Result::check(device.Get(), result, "Cannot create constant buffer");
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    Direct3D11Result::check(device.Get(), device_context->Map(state_constant_buffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped), "Cannot map constant buffer");
    *static_cast<Direct3D11StateBuffer*>(mapped.pData) = {};
    device_context->Unmap(state_constant_buffer.Get(), 0);
    auto const create_environment_buffers = [&](std::array<Microsoft::WRL::ComPtr<ID3D11Buffer>, ENVIRONMENT_BUFFER_COUNT>& buffers,
                                                std::vector<Vector4<float>>& shadow) {
        std::fill(shadow.begin(), shadow.end(), Vector4<float>{});
        for (std::size_t index = 0; index < ENVIRONMENT_BUFFER_COUNT; ++index) {
            auto const vectors = ENVIRONMENT_BUFFER_VECTORS[index];
            if (vectors == 0) {
                continue;
            }
            D3D11_BUFFER_DESC const description = {
                .ByteWidth = static_cast<UINT>(vectors) << 4,
                .Usage = D3D11_USAGE_DYNAMIC,
                .BindFlags = D3D11_BIND_CONSTANT_BUFFER,
                .CPUAccessFlags = D3D11_CPU_ACCESS_WRITE,
                .MiscFlags = 0,
                .StructureByteStride = 0,
            };
            HRESULT environment_result = S_OK;
            {
                std::scoped_lock const creation_lock(creation_mutex());
                environment_result = device->CreateBuffer(&description, nullptr, buffers[index].ReleaseAndGetAddressOf());
            }
            Direct3D11Result::check(device.Get(), environment_result, "Cannot create constant buffer");
            D3D11_MAPPED_SUBRESOURCE environment = {};
            Direct3D11Result::check(device.Get(), device_context->Map(buffers[index].Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &environment),
                                    "Cannot map constant buffer");
            std::memcpy(environment.pData, shadow.data(), description.ByteWidth);
            device_context->Unmap(buffers[index].Get(), 0);
        }
    };
    create_environment_buffers(vertex_environment_buffers, vertex_constant_shadow);
    create_environment_buffers(pixel_environment_buffers, pixel_constant_shadow);
}

void Direct3D11Renderer::release_pipeline_objects() {
    for (std::size_t index = 0; index < FRAME_LATENCY_QUERY_COUNT; ++index) {
        frame_latency_queries[index].Reset();
        frame_latency_pending[index] = 0;
    }
    quad_input_layout.Reset();
    linear_clamp_sampler.Reset();
    point_clamp_sampler.Reset();
    quad_texture_pixel_shader.Reset();
    quad_vertex_shader.Reset();
    quad_black_pixel_shader.Reset();
    quad_vertex_buffer.Reset();
    bound_vertex_constant_buffer = nullptr;
    state_constant_buffer.Reset();
    for (auto& buffer : vertex_environment_buffers) {
        buffer.Reset();
    }
    for (auto& buffer : pixel_environment_buffers) {
        buffer.Reset();
    }
    quad_blend_state.reset();
    bound_blend_state = nullptr;
    depth_stencil_states.reset();
    rasterizer_states.reset();
}

void Direct3D11Renderer::release_window_objects() {
    release_pipeline_objects();
    if (head_mounted_display_attached) {
        head_mounted_display_attached = false;
    }
    if (generated_index_buffer != nullptr && generated_index_buffer.Get() == bound_index_buffer) {
        ++element_buffer_bind_count;
        device_context->IASetIndexBuffer(nullptr, DXGI_FORMAT_R16_UINT, 0);
    }
    generated_index_buffer.Reset();
    for (std::size_t index = 0; index < DYNAMIC_INDEX_BUFFER_COUNT; ++index) {
        dynamic_index_buffer_positions[index] = 0;
        if (dynamic_index_buffers[index] != nullptr && dynamic_index_buffers[index].Get() == bound_index_buffer) {
            ++element_buffer_bind_count;
            device_context->IASetIndexBuffer(nullptr, DXGI_FORMAT_R16_UINT, 0);
        }
        dynamic_index_buffers[index].Reset();
        dynamic_index_buffer_queries[index].Reset();
    }
    dynamic_index_buffer_index = 0;
    if (instance_vertex_buffer != nullptr) {
        if (instance_vertex_buffer.Get() == bound_vertex_buffers[1]) {
            ID3D11Buffer* const buffer = nullptr;
            UINT const stride = 0;
            UINT const offset = 0;
            device_context->IASetVertexBuffers(1, 1, &buffer, &stride, &offset);
            bound_vertex_buffers[1] = nullptr;
        }
        instance_vertex_buffer.Reset();
    }
}

void Direct3D11Renderer::release_swap_chain() {
    auto const exclusive = window_fullscreen_mode() == FullscreenMode::exclusive;
    current_render_target = nullptr;
    if (default_render_target_view != nullptr) {
        leveled_log()(LogLevel::detail, "%s\n", "Release DefaultRTView");
        default_render_target_view.Reset();
    }
    window_texture.Reset();
    if (default_depth_stencil_view != nullptr) {
        leveled_log()(LogLevel::detail, "%s\n", "Release DefaultDSView");
        default_depth_stencil_view.Reset();
    }
    if (default_depth_stencil_buffer != nullptr) {
        leveled_log()(LogLevel::detail, "%s\n", "Release DefaultDSBuffer");
        default_depth_stencil_buffer.Reset();
    }
    sampler_states.clear();
    bound_samplers = {};
    release_pipeline_objects();
    if (renderer_object_count() != 0) {
        log_detail("Still contains renderer objects: %d\n", renderer_object_count());
    }
    if (swap_chain != nullptr) {
        if (device_context != nullptr) {
            leveled_log()(LogLevel::detail, "%s\n", "Context ClearState");
            device_context->ClearState();
            invalidate_pipeline_bindings();
            leveled_log()(LogLevel::detail, "%s\n", "Context Flush");
            device_context->Flush();
            if (device != nullptr) {
                Microsoft::WRL::ComPtr<ID3D11Query> query;
                create_event_query(query);
                if (query != nullptr) {
                    device_context->End(query.Get());
                    device_context->Flush();
                    context.wait_for_event_query(query.Get(), true);
                }
            }
        }
        auto const previous_transition = std::exchange(swap_chain_transition_active, true);
        if (exclusive) {
            leveled_log()(LogLevel::detail, "%s\n", "SetFullscreenState(false, nullptr)");
            swap_chain->SetFullscreenState(FALSE, nullptr);
            Microsoft::WRL::ComPtr<IDXGIFactory> factory;
            factory_of_device(factory);
            if (factory != nullptr) {
                leveled_log()(LogLevel::detail, "%s\n", "MakeWindowAssociation(NULL, 0)");
                factory->MakeWindowAssociation(nullptr, 0);
            }
        }
        leveled_log()(LogLevel::detail, "%s\n", "Release SwapChain");
        swap_chain.Reset();
        swap_chain_transition_active = previous_transition;
    }
    window_handle = nullptr;
}

void Direct3D11Renderer::recreate_back_buffer(std::int32_t reason, char const* reason_text) {
    RendererContextLock const context_lock(this);
    log_detail("recreateBackBufferAfterResizeOrFullscreenChange(%d, %s)...\n", reason, reason_text);
    auto const default_target = current_render_target == nullptr;
    if (default_target) {
        context.unbind_all_shader_resources();
        leveled_log()(LogLevel::detail, "%s\n", "OMSetRenderTargets...");
        device_context->OMSetRenderTargets(0, nullptr, nullptr);
    }
    if (default_depth_stencil_view != nullptr) {
        leveled_log()(LogLevel::detail, "%s\n", "Release DSV...");
        default_depth_stencil_view.Reset();
    }
    if (default_depth_stencil_buffer != nullptr) {
        leveled_log()(LogLevel::detail, "%s\n", "Release DefaultDSBuffer...");
        default_depth_stencil_buffer.Reset();
    }
    if (default_render_target_view != nullptr) {
        leveled_log()(LogLevel::detail, "%s\n", "Release RTV...");
        default_render_target_view.Reset();
    }
    window_texture.Reset();
    auto const& size = back_buffer_size();
    if (reason != 0) {
        if (swap_chain == nullptr) {
            return;
        }
        leveled_log()(LogLevel::detail, "%s", "GetFullscreenState... ");
        BOOL fullscreen = FALSE;
        if (swap_chain->GetFullscreenState(&fullscreen, nullptr) == S_OK) {
            log_detail("%d\n", static_cast<int>(fullscreen));
        }
        swap_chain_description.BufferDesc.Width = static_cast<UINT>(size.width);
        swap_chain_description.BufferDesc.Height = static_cast<UINT>(size.height);
        fill_swap_chain_flags(fullscreen != FALSE, vertical_sync);
    }
    if (swap_chain != nullptr) {
        leveled_log()(LogLevel::detail, "%s\n", "ResizeBuffers...");
        Direct3D11Result::check(device.Get(),
                                swap_chain->ResizeBuffers(swap_chain_description.BufferCount, swap_chain_description.BufferDesc.Width,
                                                          swap_chain_description.BufferDesc.Height, swap_chain_description.BufferDesc.Format,
                                                          swap_chain_description.Flags),
                                "ResizeBuffers returned an error");
        leveled_log()(LogLevel::detail, "%s\n", "GetBuffer...");
        leveled_log()(LogLevel::detail, "%s\n", "Create RTV...");
        create_render_target_view();
        if (default_depth_buffer) {
            create_default_depth_buffer(&size, swap_chain_description.SampleDesc);
        }
        if (default_target) {
            leveled_log()(LogLevel::detail, "%s", "OMSetRenderTargets...\n");
            auto* const render_target_view = default_render_target_view.Get();
            device_context->OMSetRenderTargets(1, &render_target_view, default_depth_stencil_view.Get());
            leveled_log()(LogLevel::detail, "%s", "setViewport...\n");
            ViewportRectangle const rectangle = {.x = 0, .y = 0, .width = size.width, .height = size.height};
            context.set_viewport(&rectangle);
        }
    }
    auto const* const target = context.get_render_target();
    BackBufferSize const target_size = target != nullptr ? BackBufferSize{.width = target->width, .height = target->height} : back_buffer_size();
    RendererContext::store_viewport_state(&target_size, &viewport_cache());
    leveled_log()(LogLevel::detail, "%s", "...recreateBackBufferAfterResizeOrFullscreenChange\n");
}

void Direct3D11Renderer::resize_back_buffer(BackBufferSize const* size, std::int32_t resize_type) {
    RendererContextLock const context_lock(this);
    if (swap_chain_transition_active) {
        return;
    }
    if (requested_back_buffer_size.width == size->width && requested_back_buffer_size.height == size->height && requested_resize_type == resize_type) {
        return;
    }
    requested_back_buffer_size = *size;
    requested_resize_type = resize_type;
    if (device == nullptr || device_context == nullptr) {
        return;
    }
    if (window_fullscreen_mode() != FullscreenMode::native && size->width > 0 && size->height > 0 && resize_type != 1) {
        back_buffer_size() = {.width = std::max(size->width, 1), .height = std::max(size->height, 1)};
        recreate_back_buffer(2, "C");
    }
    if (window_created) {
        renderer_listener()->on_resize(size->width, size->height, resize_type);
    }
}

void Direct3D11Renderer::present_frame(std::vector<void (*)()> const& before_hooks, std::vector<void (*)()> const& after_hooks) {
    if (present_active) {
        return;
    }
    present_active = true;
    auto const& size = back_buffer_size();
    if (size.width < 1 || size.height < 1 || swap_chain == nullptr || device == nullptr || device_context == nullptr) {
        present_active = false;
        return;
    }
    renderer_listener()->update();
    {
        RendererContextLock const context_lock(this);
        renderer_listener()->render(context_lock.context);
        if (alternate_frame_rendering) {
            context.unbind_all_shader_resources();
            context.bind_default_render_target();
        }
        for (auto hook : before_hooks) {
            hook();
        }
        copy_window_to_back_buffer();
        UINT const flags = flip_model && !vertical_sync ? DXGI_PRESENT_ALLOW_TEARING : 0;
        auto const result = swap_chain->Present(vertical_sync ? 1 : 0, flags);
        if (result < 0) {
            log_error("Failed to call SwapChain->Present: %s\n", Direct3D11Result::text(device.Get(), result).c_str());
            Direct3D11Result::handle_device_error(device.Get(), result);
        }
        for (auto hook : after_hooks) {
            hook();
        }
        renderer_listener()->finish_frame();
        if (alternate_frame_rendering) {
            ++alternate_frame_rendering_frame;
            if (alternate_frame_rendering_frame == alternate_frame_rendering_gpu_count) {
                alternate_frame_rendering_frame = 0;
            }
        }
    }
    present_active = false;
}

void Direct3D11Renderer::on_activation_changed(bool active) {
    RendererContextLock const context_lock(this);
    if (window_fullscreen_mode() != FullscreenMode::native || window_handle == nullptr) {
        return;
    }
    SetWindowPos(window_handle, active ? HWND_TOPMOST : HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void Direct3D11Renderer::get_vector(RendererVector type, float* value) const {
    if (type == RendererVector::window_background_color) {
        value[0] = static_cast<float>(window_background_color[0]) / 255.0f;
        value[1] = static_cast<float>(window_background_color[1]) / 255.0f;
        value[2] = static_cast<float>(window_background_color[2]) / 255.0f;
        value[3] = 1.0f;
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

void Direct3D11Renderer::get_integer(RendererInteger type, std::int32_t* value) const {
    switch (type) {
    case RendererInteger::maximum_texture_units:
        *value = 0x10;
        return;
    case RendererInteger::maximum_texture_size:
        *value = static_cast<std::int32_t>(maximum_texture_size);
        return;
    case RendererInteger::maximum_primitive_count:
        *value = static_cast<std::int32_t>(maximum_primitive_count);
        return;
    case RendererInteger::maximum_cube_map_size:
        *value = static_cast<std::int32_t>(maximum_cube_map_size);
        return;
    case RendererInteger::maximum_array_layers:
        *value = D3D11_REQ_TEXTURE2D_ARRAY_AXIS_DIMENSION;
        return;
    case RendererInteger::maximum_anisotropy:
        *value = static_cast<std::int32_t>(maximum_anisotropy);
        return;
    case RendererInteger::multisample_mode_count:
        *value = static_cast<std::int32_t>(multisample_modes.size());
        return;
    case RendererInteger::multisample_samples: {
        auto const index = *value;
        if (index > 0 && static_cast<std::size_t>(index) < multisample_modes.size()) {
            *value = static_cast<std::int32_t>(multisample_modes[static_cast<std::size_t>(index)].Count);
            return;
        }
        *value = 1;
        return;
    }
    case RendererInteger::multisample_mode:
        *value = multisample_mode;
        return;
    case RendererInteger::maximum_varying_vectors:
        *value = 0x20;
        return;
    case RendererInteger::opengl_version:
        *value = 0;
        return;
    case RendererInteger::maximum_color_attachments:
        *value = 8;
        return;
    default:
        Renderer::get_integer(type, value);
        return;
    }
}

bool Direct3D11Renderer::get_boolean(RendererBoolean type) const {
    switch (type) {
    case RendererBoolean::multisampling:
        return multisample_mode >= 1 && multisample_mode <= 0xfe;
    case RendererBoolean::multisample_textures:
    case RendererBoolean::seamless_cube_maps:
    case RendererBoolean::red_green_textures:
    case RendererBoolean::rgb10a2_render_targets:
    case RendererBoolean::compact_deferred_formats:
        return feature_level >= D3D_FEATURE_LEVEL_10_0;
    case RendererBoolean::texture_fetch:
        return feature_level >= D3D_FEATURE_LEVEL_10_1;
    case RendererBoolean::frame_buffer_objects:
    case RendererBoolean::depth_textures:
    case RendererBoolean::non_power_of_two_textures:
    case RendererBoolean::s3tc_compression:
    case RendererBoolean::automatic_mipmaps:
    case RendererBoolean::hardware_shadow_mapping:
    case RendererBoolean::hardware_shadow_mapping_pcf:
    case RendererBoolean::separate_sampler_registers:
    case RendererBoolean::direct3d_11:
    case RendererBoolean::texture_lod_bias:
    case RendererBoolean::polygon_offset:
    case RendererBoolean::vertex_buffer_pooling_disabled:
    case RendererBoolean::instancing:
        return true;
    case RendererBoolean::bgra_read_preferred:
    case RendererBoolean::bgra_upload_preferred:
        return bgra_supported;
    case RendererBoolean::bgr5x1_textures:
    case RendererBoolean::bgr5a1_textures:
    case RendererBoolean::direct3d_9:
    case RendererBoolean::opengl:
    case RendererBoolean::depth_buffer_float:
        return false;
    case RendererBoolean::amd_vendor:
        return amd_adapter;
    case RendererBoolean::nvidia_vendor:
        return nvidia_adapter;
    case RendererBoolean::mrt_srgb_write_detection:
        return feature_level < D3D_FEATURE_LEVEL_10_0;
    default:
        return Renderer::get_boolean(type);
    }
}

void Direct3D11Renderer::get_name(RendererName type, std::string* name) const {
    if (type == RendererName::full) {
        name->assign("Direct3D 11 (Feature Level " + Direct3D11Result::feature_level_name(feature_level) + ")");
        return;
    }
    if (type == RendererName::short_name) {
        name->assign("D3D11");
        return;
    }
    if (type == RendererName::device) {
        name->assign(adapter_name);
        return;
    }
    Renderer::get_name(type, name);
}

FrameLatencyMode Direct3D11Renderer::set_frame_latency_mode(FrameLatencyMode mode) {
    auto const previous = frame_latency_mode();
    frame_latency_index = 0;
    if (mode == previous) {
        return previous;
    }
    frame_latency_mode() = mode;
    if (dxgi_device == nullptr) {
        return previous;
    }
    UINT latency = 0;
    if (mode == FrameLatencyMode::single_buffered) {
        latency = 1;
    } else if (mode == FrameLatencyMode::double_buffered) {
        latency = 2 + (alternate_frame_rendering ? 1 : 0);
    } else if (mode == FrameLatencyMode::triple_buffered) {
        latency = 3 + (alternate_frame_rendering ? 1 : 0);
    }
    dxgi_device->SetMaximumFrameLatency(latency);
    return previous;
}

void Direct3D11Renderer::invalidate_render_state_cache() {
    invalidate_pipeline_bindings();
    rasterizer_dirty = true;
    depth_stencil_dirty = true;
}

D3D11_COMPARISON_FUNC Direct3D11Renderer::comparison_function(CompareFunction function) {
    switch (function) {
    case CompareFunction::always:
        return D3D11_COMPARISON_ALWAYS;
    case CompareFunction::equal:
        return D3D11_COMPARISON_EQUAL;
    case CompareFunction::less_equal:
        return D3D11_COMPARISON_LESS_EQUAL;
    case CompareFunction::less:
        return D3D11_COMPARISON_LESS;
    case CompareFunction::not_equal:
        return D3D11_COMPARISON_NOT_EQUAL;
    case CompareFunction::greater:
        return D3D11_COMPARISON_GREATER;
    case CompareFunction::greater_equal:
        return D3D11_COMPARISON_GREATER_EQUAL;
    }
    throw RuntimeException("D3D11: unknown rpCompareToD3D11", true);
}

D3D11_STENCIL_OP Direct3D11Renderer::stencil_operation(StencilOperation operation) {
    switch (operation) {
    case StencilOperation::keep:
        return D3D11_STENCIL_OP_KEEP;
    case StencilOperation::replace:
        return D3D11_STENCIL_OP_REPLACE;
    case StencilOperation::increment:
        return D3D11_STENCIL_OP_INCR;
    }
    throw RuntimeException("unknown rpToStencilOp", true);
}

D3D11_BLEND Direct3D11Renderer::color_blend(BlendFactor factor) {
    switch (factor) {
    case BlendFactor::one:
        return D3D11_BLEND_ONE;
    case BlendFactor::source_color:
        return D3D11_BLEND_SRC_COLOR;
    case BlendFactor::destination_color:
        return D3D11_BLEND_DEST_COLOR;
    case BlendFactor::source_alpha:
        return D3D11_BLEND_SRC_ALPHA;
    case BlendFactor::destination_alpha:
        return D3D11_BLEND_DEST_ALPHA;
    case BlendFactor::one_minus_source_alpha:
        return D3D11_BLEND_INV_SRC_ALPHA;
    case BlendFactor::one_minus_source_color:
        return D3D11_BLEND_INV_SRC_COLOR;
    case BlendFactor::one_minus_destination_alpha:
        return D3D11_BLEND_INV_DEST_ALPHA;
    case BlendFactor::one_minus_destination_color:
        return D3D11_BLEND_INV_DEST_COLOR;
    default:
        return D3D11_BLEND_ZERO;
    }
}

D3D11_BLEND Direct3D11Renderer::alpha_blend(BlendFactor factor) {
    switch (factor) {
    case BlendFactor::one:
        return D3D11_BLEND_ONE;
    case BlendFactor::source_color:
    case BlendFactor::source_alpha:
        return D3D11_BLEND_SRC_ALPHA;
    case BlendFactor::destination_color:
    case BlendFactor::destination_alpha:
        return D3D11_BLEND_DEST_ALPHA;
    case BlendFactor::one_minus_source_alpha:
    case BlendFactor::one_minus_source_color:
        return D3D11_BLEND_INV_SRC_ALPHA;
    case BlendFactor::one_minus_destination_alpha:
    case BlendFactor::one_minus_destination_color:
        return D3D11_BLEND_INV_DEST_ALPHA;
    default:
        return D3D11_BLEND_ZERO;
    }
}

void Direct3D11Renderer::write_pass_states(RenderPass const& pass, RenderProgram& commands, Direct3D11BlendStateSingleton::Description& blend,
                                           Direct3D11RenderProgram& program) {
    auto& pass_commands = commands.pass_commands;
    if (pass.instance_rendering) {
        program.instanced = true;
    }
    if (pass.stencil) {
        pass_commands.emplace_back(StencilCommand{.function = static_cast<std::uint32_t>(comparison_function(pass.stencil_compare)),
                                                  .reference = pass.stencil_reference,
                                                  .mask = pass.stencil_mask,
                                                  .fail = static_cast<std::uint32_t>(stencil_operation(pass.stencil_fail)),
                                                  .depth_fail = static_cast<std::uint32_t>(stencil_operation(pass.stencil_depth_fail)),
                                                  .depth_pass = static_cast<std::uint32_t>(stencil_operation(pass.stencil_depth_pass))});
    }
    if (pass.blend) {
        blend.enabled = true;
        if (pass.is_multiplicative_blend()) {
            blend.source_color_blend = D3D11_BLEND_ZERO;
            blend.source_alpha_blend = D3D11_BLEND_ZERO;
            blend.destination_color_blend = D3D11_BLEND_SRC_COLOR;
            blend.destination_alpha_blend = D3D11_BLEND_SRC_ALPHA;
        } else {
            blend.source_color_blend = color_blend(pass.source_blend);
            blend.source_alpha_blend = alpha_blend(pass.source_blend);
            blend.destination_color_blend = color_blend(pass.destination_blend);
            blend.destination_alpha_blend = alpha_blend(pass.destination_blend);
        }
    }
    if (pass.alpha_to_coverage) {
        blend.alpha_to_coverage = true;
    }
    if (pass.disable_culling) {
        pass_commands.emplace_back(DisableCullingCommand{});
    }
    if (pass.polygon_offset) {
        pass_commands.emplace_back(PolygonOffsetCommand{});
    }
    if (pass.disable_depth_writes) {
        pass_commands.emplace_back(DisableDepthWritesCommand{});
    }
    auto const& light = pass.light_parameters;
    if (pass.light) {
        pass_commands.emplace_back(LightCommand{.direction = {.x = light[0], .y = light[1], .z = light[2]},
                                                .color = {.x = light[3], .y = light[4], .z = light[5], .w = light[6]}});
    }
    if (pass.sun_light) {
        pass_commands.emplace_back(SunLightCommand{.direction = {.x = light[0], .y = light[1], .z = light[2]}});
    }
}

template <typename ShaderInterface>
std::shared_ptr<Direct3D11ShaderProxy<ShaderInterface>> Direct3D11Renderer::create_high_level_proxy(JobState& job, std::string const& source,
                                                                                                   HighLevelShaderLanguage language, std::uint32_t flags,
                                                                                                   char const* entry, char const* unsupported_message) {
    if (language == HighLevelShaderLanguage::failed) {
        return {};
    }
    if (language != HighLevelShaderLanguage::hlsl_4_0 && language != HighLevelShaderLanguage::hlsl_4_1) {
        job.add_error(unsupported_message);
        return {};
    }
    auto proxy = std::make_shared<Direct3D11ShaderProxy<ShaderInterface>>(source, flags, language, entry);
    proxy->submit();
    return proxy;
}

template <typename ShaderInterface>
std::shared_ptr<Direct3D11Shader<ShaderInterface>> Direct3D11Renderer::load_low_level_shader(JobState& job, ShaderStage stage, FilePath const& path,
                                                                                            ShaderDefines& defines, char const* text, ShaderFlag flags) {
    std::shared_ptr<Direct3D11Shader<ShaderInterface>> shader;
    SharedResourceKey key;
    if (!build_shader_resource_key(job, stage, path, defines, &flags, key)) {
        return shader;
    }
    shader = get_shared_resource_as<Direct3D11Shader<ShaderInterface>>(key);
    if (shader != nullptr) {
        return shader;
    }
    lowlevelshader::LowLevelShaderProgram program;
    lowlevelshader::LowLevelShaderParser parser;
    parser.add_defines(defines);
    auto const type = stage == ShaderStage::vertex ? lowlevelshader::ProgramType::vertex : lowlevelshader::ProgramType::fragment;
    if (!parser.parse(type, path, static_cast<std::uint8_t>(has_flag(flags, ShaderFlag::debug)), text, program)) {
        job.add_error_formatted("Error in LowLevelShaderProgram...\n%s", parser.error_message.c_str());
        return shader;
    }
    if (has_flag(flags, ShaderFlag::debug)) {
        program.options |= HLSLLowLevelShaderProgramCodeGenerator::DUMP_SOURCE_OPTION;
    }
    std::string source;
    HLSLLowLevelShaderProgramCodeGenerator generator;
    ShaderReflection reflection;
    std::int32_t color_attachments = 0;
    get_integer(RendererInteger::maximum_color_attachments, &color_attachments);
    if (!generator.generate(color_attachments, program, source, reflection)) {
        job.add_error_formatted("Error in LowLevelShaderProgram...\n%s", generator.error_message.c_str());
        log_source_dump(source);
        return shader;
    }
    SharedResourceKey proxy_key;
    build_shared_resource_key(proxy_key, stage == ShaderStage::vertex ? "Direct3D11ShaderProxy<VS>" : "Direct3D11ShaderProxy<PS>", source.size(),
                              source.data());
    auto proxy = get_shared_resource_as<Direct3D11ShaderProxy<ShaderInterface>>(proxy_key);
    if (proxy == nullptr) {
        auto const target = reflection.multisample_texture ? HighLevelShaderLanguage::hlsl_4_1 : HighLevelShaderLanguage::hlsl_4_0;
        proxy = std::make_shared<Direct3D11ShaderProxy<ShaderInterface>>(source, program.options, target, "main");
        proxy->submit();
        register_shared_resource(proxy_key, proxy);
    }
    shader = std::make_shared<Direct3D11Shader<ShaderInterface>>(proxy);
    std::swap(shader->reflection, reflection);
    register_shared_resource(key, shader);
    return shader;
}

void Direct3D11Renderer::write_high_level_env_bindings(JobState& job, RenderPass const& pass, bool native_description,
                                                       Direct3D11Shader<ID3D11VertexShader>* vertex_shader,
                                                       Direct3D11Shader<ID3D11PixelShader>* pixel_shader) {
    for (auto const& binding : pass.uniform_block_bindings) {
        if (!native_description) {
            add_job_warning_formatted(job, "%s", "Shader reflection requires native shader description");
            continue;
        }
        if (binding.block_name.empty()) {
            add_job_warning_formatted(job, "%s", "Invalid highlevel env state buffer name");
            continue;
        }
        auto const* const buffer = pass.high_level_description->content->find_constant_buffer(binding.block_name);
        if (buffer == nullptr) {
            add_job_warning_formatted(job, "%s", "highlevel env state buffer name not found in description");
            continue;
        }
        auto const location = buffer->uniform_offset(binding.name);
        if (location == -1) {
            add_job_warning_formatted(job, "%s", "highlevel env state element name not found in uniform buffer");
            continue;
        }
        auto const add_binding = [&](ID3D11ShaderReflection* reflection, ShaderReflection& target) {
            if (reflection == nullptr) {
                add_job_warning_formatted(job, "%s", "Shader requires reflection interface");
                return;
            }
            D3D11_SHADER_INPUT_BIND_DESC description = {};
            if (reflection->GetResourceBindingDescByName(binding.block_name.c_str(), &description) != S_OK || description.Type != D3D_SIT_CBUFFER) {
                return;
            }
            target.add_high_level_env_binding(binding.state, static_cast<std::int32_t>(binding.parameter_index),
                                              static_cast<std::int32_t>(description.BindPoint), location, binding.parameters);
        };
        if (vertex_shader != nullptr && vertex_shader->proxy != nullptr) {
            add_binding(vertex_shader->proxy->acquire_reflection(), vertex_shader->reflection);
        }
        if (pixel_shader != nullptr && pixel_shader->proxy != nullptr) {
            add_binding(pixel_shader->proxy->acquire_reflection(), pixel_shader->reflection);
        }
    }
}

void Direct3D11Renderer::write_sampler_bindings(JobState& job, RenderPass const& pass, bool native_description,
                                                Direct3D11Shader<ID3D11PixelShader>* pixel_shader, RendererShaderSetup& setup,
                                                Direct3D11RenderProgram& program) {
    for (auto const& binding : pass.sampler_bindings) {
        if (!native_description) {
            add_job_warning_formatted(job, "%s", "Shader reflection requires native shader description");
            continue;
        }
        if (binding.name.empty()) {
            add_job_warning_formatted(job, "%s", "Invalid samplerState identifier");
            continue;
        }
        if (pixel_shader == nullptr || pixel_shader->proxy == nullptr) {
            continue;
        }
        auto* const reflection = pixel_shader->proxy->acquire_reflection();
        if (reflection == nullptr) {
            add_job_warning_formatted(job, "%s", "Shader requires reflection interface");
            continue;
        }
        D3D11_SHADER_INPUT_BIND_DESC bind = {};
        if (reflection->GetResourceBindingDescByName(binding.name.c_str(), &bind) != S_OK || bind.Type != D3D_SIT_SAMPLER ||
            bind.BindPoint >= SHADER_RESOURCE_SLOT_COUNT) {
            continue;
        }
        D3D11_SAMPLER_DESC description = {
            .Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT,
            .AddressU = binding.clamp_s ? D3D11_TEXTURE_ADDRESS_CLAMP : D3D11_TEXTURE_ADDRESS_WRAP,
            .AddressV = binding.clamp_t ? D3D11_TEXTURE_ADDRESS_CLAMP : D3D11_TEXTURE_ADDRESS_WRAP,
            .AddressW = binding.clamp_r ? D3D11_TEXTURE_ADDRESS_CLAMP : D3D11_TEXTURE_ADDRESS_WRAP,
            .MipLODBias = 0,
            .MaxAnisotropy = 1,
            .ComparisonFunc = D3D11_COMPARISON_NEVER,
            .BorderColor = {},
            .MinLOD = 0,
            .MaxLOD = D3D11_FLOAT32_MAX,
        };
        if (binding.filter_level == SamplerFilterType::point) {
            description.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
        } else if (binding.filter_level == SamplerFilterType::linear_shadow) {
            description.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
            description.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
        } else if (binding.filter_level == SamplerFilterType::point_shadow) {
            description.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_MIP_POINT;
            description.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
        }
        auto const sampler = Direct3D11SharedSamplerState::obtain(description, false);
        if (sampler == nullptr) {
            continue;
        }
        program.samplers.push_back({.slot = bind.BindPoint, .sampler = sampler.get()});
        setup.add_resource(sampler);
    }
}

void Direct3D11Renderer::write_texture_command(RendererShaderSetup& setup, RenderProgram& commands, TextureBinding const& binding,
                                               std::uint32_t texture_register, bool with_sampler) {
    auto const write_white_texture = [&] {
        auto const texture = white_texture();
        if (texture == nullptr) {
            return;
        }
        setup.add_resource(texture);
        commands.pass_commands.emplace_back(TextureCommand{.unit = texture_register, .texture = texture.get(), .with_sampler = with_sampler});
    };
    switch (binding.type) {
    case TextureBindingType::animated: {
        if (binding.animation_textures.empty()) {
            write_white_texture();
            return;
        }
        AnimatedTextureCommand command{.unit = texture_register, .with_sampler = with_sampler, .frequency = binding.animation_frequency};
        for (auto const& texture : binding.animation_textures) {
            setup.add_resource(texture);
            command.textures.push_back(texture.get());
        }
        commands.queue_commands.emplace_back(std::move(command));
        return;
    }
    case TextureBindingType::queued_texture:
        commands.queue_commands.emplace_back(EntityVideoTextureCommand{.unit = texture_register, .with_sampler = with_sampler, .value = binding.value});
        return;
    case TextureBindingType::texture_slot:
        if (binding.value < GLOBAL_TEXTURE_COUNT) {
            commands.pass_commands.emplace_back(TextureSlotCommand{.unit = texture_register, .slot = binding.value, .with_sampler = with_sampler});
            return;
        }
        write_white_texture();
        return;
    case TextureBindingType::texture:
        if (binding.texture == nullptr) {
            return;
        }
        if (binding.secondary_texture != nullptr) {
            setup.add_resource(binding.secondary_texture);
        }
        setup.add_resource(binding.texture);
        commands.pass_commands.emplace_back(TextureCommand{.unit = texture_register, .texture = binding.texture.get(), .with_sampler = with_sampler});
        return;
    case TextureBindingType::queued_pair:
        commands.queue_commands.emplace_back(
            EntityTextureCommand{.unit = texture_register, .with_sampler = with_sampler, .value = binding.value, .flags = binding.flags});
        return;
    case TextureBindingType::queued_unit:
        commands.queue_commands.emplace_back(ObjectTextureCommand{.unit = texture_register, .with_sampler = with_sampler});
        return;
    default:
        return;
    }
}

void Direct3D11Renderer::write_texture_bindings(JobState& job, RenderPass const& pass, bool native_description,
                                                Direct3D11Shader<ID3D11PixelShader>* pixel_shader, RendererShaderSetup& setup, RenderProgram& commands) {
    for (auto const& binding : pass.texture_bindings) {
        auto texture_register = binding.unit;
        auto assigned = true;
        if (!binding.name.empty()) {
            assigned = false;
            if (!native_description) {
                add_job_warning_formatted(job, "%s", "Shader reflection requires native shader description");
            } else if (pixel_shader != nullptr && pixel_shader->proxy != nullptr) {
                auto* const reflection = pixel_shader->proxy->acquire_reflection();
                if (reflection == nullptr) {
                    add_job_warning_formatted(job, "%s", "Shader requires reflection interface");
                } else {
                    D3D11_SHADER_INPUT_BIND_DESC bind = {};
                    if (reflection->GetResourceBindingDescByName(binding.name.c_str(), &bind) == S_OK && bind.Type == D3D_SIT_TEXTURE &&
                        bind.BindPoint < SHADER_RESOURCE_SLOT_COUNT) {
                        texture_register = static_cast<std::int32_t>(bind.BindPoint);
                        assigned = true;
                    }
                }
            }
        }
        if (!assigned || texture_register == -1) {
            log_warning("D3D11: Ignoring tex state because '%s' not used in shader or no texture register assigned\n", binding.name.c_str());
            continue;
        }
        ASSERT(texture_register >= 0 && texture_register < static_cast<std::int32_t>(SHADER_RESOURCE_SLOT_COUNT));
        write_texture_command(setup, commands, binding, static_cast<std::uint32_t>(texture_register), !binding.no_sampler_from_texture);
    }
}

std::uint32_t Direct3D11Renderer::bind_setup_attribute_mask(JobState& job, VertexBufferBindSetup const& bind_setup) {
    std::uint32_t mask = 0;
    auto count = std::uint32_t{bind_setup.binding_count};
    if (count > MAXIMUM_BIND_SETUP_ATTRIBUTES) {
        add_job_warning_formatted(job, "Too many attribs in bind setup: %d", static_cast<int>(count));
        count = MAXIMUM_BIND_SETUP_ATTRIBUTES;
    }
    for (std::uint32_t index = 0; index < count; ++index) {
        auto const attribute = std::uint32_t{bind_setup.bindings[index].attribute};
        if (attribute < MAX_VERTEX_ATTRIB_ARRAYS) {
            mask |= 1u << attribute;
        } else {
            add_job_warning_formatted(job, "Unknown attrib array in bind setup: %d", static_cast<int>(attribute));
        }
    }
    for (auto const instance_attribute : bind_setup.instance_attributes) {
        if (instance_attribute == UINT8_MAX) {
            continue;
        }
        ASSERT(instance_attribute < MAX_VERTEX_ATTRIB_ARRAYS);
        mask |= 1u << instance_attribute;
    }
    return mask;
}

std::vector<Direct3D11RenderProgram::EnvironmentConstant> Direct3D11Renderer::environment_constants(ShaderReflection const& reflection,
                                                                                                  std::vector<EnvironmentState> const& states,
                                                                                                  bool object_states) {
    std::vector<Direct3D11RenderProgram::EnvironmentConstant> constants;
    for (auto const& state : states) {
        if (is_object_environment_state(state.state) != object_states) {
            continue;
        }
        auto const location = reflection.env_register(state.parameter_index);
        if (location == -1) {
            continue;
        }
        if (state.count + location > static_cast<std::int32_t>(CONSTANT_BUFFER_VECTORS)) {
            Tools::intern_error("Too many shader constants");
        }
        constants.push_back({.state = state.state, .destination = location, .parameters = state.parameters});
    }
    for (auto const& binding : reflection.high_level_env_bindings) {
        if (is_object_environment_state(binding.state) != object_states) {
            continue;
        }
        if (binding.buffer_register != 1) {
            log_warning("D3D11: Wrong HLSL Buffer (register=b%d) for env state. Needs to be %d.\n", binding.buffer_register, 1);
            continue;
        }
        if (binding.location < 0 || binding.location + binding.vector_count > static_cast<std::int32_t>(CONSTANT_BUFFER_VECTORS)) {
            log_warning("D3D11: Too large HLSL env state buffer location\n");
            continue;
        }
        constants.push_back({.state = binding.state, .destination = binding.location, .parameters = binding.parameters});
    }
    return constants;
}

void Direct3D11Renderer::write_stage_constants(ShaderReflection const& reflection, std::vector<EnvironmentState> const& states,
                                               std::vector<StateParameterUsage> const& locals, std::vector<StateParameterUsage> const& fades,
                                               std::vector<QueueParameter> const& queue_parameters, std::size_t stage, ShaderFlag flags,
                                               Direct3D11RenderProgram& program, RenderProgram& commands, char const* stage_name,
                                               char const* debug_format) {
    auto& constants = program.stages[stage];
    auto const vector_count = std::max({ShaderReflection::usage_extent(locals), reflection.environment_state_extent(states),
                                        reflection.queue_parameter_extent(queue_parameters), reflection.high_level_env_binding_extent(),
                                        ShaderReflection::usage_extent(fades)});
    constants.vector_count = vector_count;
    constants.buffer_index = -1;
    if (vector_count != 0) {
        for (std::size_t index = 0; index < ENVIRONMENT_BUFFER_COUNT; ++index) {
            if (vector_count <= ENVIRONMENT_BUFFER_VECTORS[index]) {
                constants.buffer_index = static_cast<std::int32_t>(index);
                break;
            }
        }
    }
    if (vector_count > 0 && constants.buffer_index == -1) {
        std::string message;
        format_text(message, "Too many %s env params", stage_name);
        throw RuntimeException(message, true);
    }
    constants.pass_environment = environment_constants(reflection, states, true);
    for (auto const& local : locals) {
        ASSERT(!local.state_buffer);
        ASSERT(local.register_offset >= 0);
        ASSERT(local.binding >= lowlevelshader::ProgramParameterBinding::matrix_projection);
        constants.object_locals.push_back({.binding = local.binding, .destination = local.register_offset});
    }
    constants.object_environment = environment_constants(reflection, states, false);
    auto const array = static_cast<std::uint32_t>(stage);
    for (auto const& parameter : queue_parameters) {
        if (parameter.count <= 0) {
            continue;
        }
        auto const location = reflection.env_register(static_cast<std::int32_t>(parameter.environment_index));
        if (location == -1) {
            continue;
        }
        if (parameter.count + location > static_cast<std::int32_t>(CONSTANT_BUFFER_VECTORS)) {
            Tools::intern_error("Too many shader constants");
        }
        if (has_flag(flags, ShaderFlag::debug)) {
            log_detail(debug_format, parameter.environment_index, parameter.parameter_index, parameter.count, location);
        }
        commands.queue_commands.emplace_back(EntityParametersCommand{
            .first = parameter.parameter_index, .count = static_cast<std::uint32_t>(parameter.count), .array = array, .destination = location});
    }
    for (auto const& fade : fades) {
        ASSERT(!fade.state_buffer);
        ASSERT(fade.register_offset >= 0);
        commands.queue_commands.emplace_back(FadeCommand{.array = array, .destination = fade.register_offset});
    }
}

bool Direct3D11Renderer::setup_pass_shader(JobState& job, Material*, UniversalRenderProgram const& universal, RenderPass const& pass,
                                           RendererShaderSetup& setup, void* pass_setup, RenderProgram& commands) {
    auto succeeded = true;
    auto native_description = false;
    auto program = std::make_shared<Direct3D11RenderProgram>();
    Direct3D11BlendStateSingleton::Description blend;
    auto const pass_flags = static_cast<std::uint32_t>(pass.flags) | static_cast<std::uint32_t>(universal.flags);
    auto const shader_flags = static_cast<ShaderFlag>(pass_flags);
    std::shared_ptr<Direct3D11Shader<ID3D11VertexShader>> vertex_shader;
    std::shared_ptr<Direct3D11Shader<ID3D11PixelShader>> pixel_shader;
    auto const* const description = pass.high_level_description.get();
    if (description != nullptr) {
        auto const reflected = pass.requires_shader_reflection();
        auto const sources = description->generate_glsl_sources(job, this);
        auto const stage_flags = [&](std::uint32_t flags, std::uint32_t strict_flag, std::uint32_t unoptimized_flag) {
            if ((pass_flags & strict_flag) != 0) {
                flags |= Direct3D11ShaderCompileRequest::STRICTNESS;
            }
            if ((pass_flags & DEBUG_SHADER_FLAG) != 0) {
                flags |= Direct3D11ShaderCompileRequest::DISASSEMBLY;
            }
            if ((pass_flags & unoptimized_flag) != 0) {
                flags |= Direct3D11ShaderCompileRequest::NO_OPTIMIZATION;
            }
            if (reflected) {
                flags |= Direct3D11ShaderCompileRequest::REFLECTION;
            }
            if ((pass_flags & REPORT_WARNINGS_FLAG) != 0) {
                flags |= Direct3D11ShaderCompileRequest::WARNINGS;
            }
            return flags;
        };
        auto const vertex_proxy = create_high_level_proxy<ID3D11VertexShader>(
            job, sources.vertex_source, sources.vertex_language,
            stage_flags(sources.vertex_flags, STRICT_VERTEX_SHADER_FLAG, UNOPTIMIZED_VERTEX_SHADER_FLAG), "mainVS",
            "D3D11: unsupported vertex shader format");
        if (vertex_proxy == nullptr) {
            succeeded = false;
        }
        auto const pixel_proxy = create_high_level_proxy<ID3D11PixelShader>(
            job, sources.fragment_source, sources.fragment_language,
            stage_flags(sources.fragment_flags, STRICT_PIXEL_SHADER_FLAG, UNOPTIMIZED_PIXEL_SHADER_FLAG), "mainPS",
            "D3D11: unsupported pixel shader format");
        if (pixel_proxy == nullptr) {
            succeeded = false;
        }
        if (succeeded) {
            vertex_shader = std::make_shared<Direct3D11Shader<ID3D11VertexShader>>(vertex_proxy);
            pixel_shader = std::make_shared<Direct3D11Shader<ID3D11PixelShader>>(pixel_proxy);
        }
        native_description = true;
    }
    write_pass_states(pass, commands, blend, *program);
    if (!succeeded) {
        return false;
    }
    if (description != nullptr) {
        write_high_level_env_bindings(job, pass, native_description, vertex_shader.get(), pixel_shader.get());
        write_sampler_bindings(job, pass, native_description, pixel_shader.get(), setup, *program);
    }
    write_texture_bindings(job, pass, native_description, pixel_shader.get(), setup, commands);
    auto const& bind_setup = *static_cast<ShaderSetupPass*>(pass_setup)->bind_setup;
    auto const attribute_mask = bind_setup_attribute_mask(job, bind_setup);
    if (description == nullptr) {
        auto vertex_defines = pass.vertex_defines;
        auto fragment_defines = pass.fragment_defines;
        define_deferred_normal_factor(vertex_defines, fragment_defines);
        vertex_defines.define("NL3D_SUPPORTS_TEXTURE_FETCH");
        fragment_defines.define("NL3D_SUPPORTS_TEXTURE_FETCH");
        vertex_shader = load_low_level_shader<ID3D11VertexShader>(job, ShaderStage::vertex, pass.vertex_path, vertex_defines, pass.vertex_text.c_str(),
                                                                  shader_flags);
        pixel_shader = load_low_level_shader<ID3D11PixelShader>(job, ShaderStage::pixel, pass.fragment_path, fragment_defines,
                                                                pass.fragment_text.c_str(), shader_flags);
        if (vertex_shader == nullptr || pixel_shader == nullptr) {
            job.add_error("Required shader files could not be loaded");
            return false;
        }
        if (attribute_mask != vertex_shader->reflection.vertex_attribute_mask) {
            add_job_warning_formatted(job, "In file %s:", pass.vertex_path.text.c_str());
            add_job_warning_formatted(job, "Bind setup (%d) and vertex shader attributes (%d) do not match", static_cast<int>(attribute_mask),
                                      static_cast<int>(vertex_shader->reflection.vertex_attribute_mask));
        }
        auto const outputs = vertex_shader->reflection.vertex_output_mask;
        auto const inputs = pixel_shader->reflection.pixel_input_mask;
        if (outputs != inputs) {
            log_error("In files:\n%s\n%s\n", pass.vertex_path.text.c_str(), pass.fragment_path.text.c_str());
            log_error("Vertex shader and Pixel shader interfaces do not match (%d %d)\n", static_cast<int>((inputs ^ outputs) & outputs),
                      static_cast<int>((inputs ^ outputs) & inputs));
        }
    }
    auto const input_layout = SharedDirect3D11InputLayout::for_bind_setup(bind_setup, setup.vertex_format, attribute_mask);
    if (input_layout == nullptr) {
        return false;
    }
    setup.add_resource(input_layout);
    setup.add_resource(vertex_shader);
    setup.add_resource(pixel_shader);
    program->depth_function = comparison_function(pass.depth_compare);
    auto const attachments = std::min<std::size_t>(pass.color_attachment_count, MAXIMUM_COLOR_ATTACHMENTS);
    for (std::size_t attachment = 0; attachment < attachments; ++attachment) {
        blend.write_masks[attachment] = static_cast<std::uint8_t>(pass.color_masks[attachment]);
    }
    auto const blend_state = Direct3D11BlendStateSingleton::obtain(blend);
    setup.add_resource(blend_state);
    program->blend_state = blend_state.get();
    program->input_layout = input_layout.get();
    program->vertex_shader = vertex_shader->proxy.get();
    program->pixel_shader = pixel_shader->proxy.get();
    auto vertex_states = pass.vertex_environment_states;
    auto pixel_states = pass.fragment_environment_states;
    Direct3D11EnvironmentStateOptimizerCallback const vertex_callback(&vertex_shader->reflection);
    Direct3D11EnvironmentStateOptimizerCallback const pixel_callback(&pixel_shader->reflection);
    vertex_callback.optimize(&vertex_states);
    pixel_callback.optimize(&pixel_states);
    std::vector<StateParameterUsage> global_usages;
    std::array<std::vector<StateParameterUsage>, 2> local_usages;
    std::array<std::vector<StateParameterUsage>, 2> fade_usages;
    std::array<ShaderReflection const*, 2> const reflections = {&vertex_shader->reflection, &pixel_shader->reflection};
    for (std::size_t stage = 0; stage < reflections.size(); ++stage) {
        for (auto const& usage : reflections[stage]->state_parameter_usages) {
            if (usage.binding == lowlevelshader::ProgramParameterBinding::queue_lod_fade) {
                fade_usages[stage].push_back(usage);
            } else if (!usage.state_buffer) {
                local_usages[stage].push_back(usage);
            } else if (std::find(global_usages.begin(), global_usages.end(), usage) == global_usages.end()) {
                global_usages.push_back(usage);
            }
        }
    }
    MatrixStateBit state_request{};
    for (auto const& usage : global_usages) {
        add_matrix_request(0, usage.binding, &state_request);
        ASSERT(usage.binding >= lowlevelshader::ProgramParameterBinding::matrix_projection);
        program->state_constants.push_back({.binding = usage.binding, .first = usage.register_offset, .count = usage.vector_count});
    }
    program->state_matrix_request = state_request;
    MatrixStateBit object_request{};
    for (auto const& usages : local_usages) {
        for (auto const& usage : usages) {
            add_matrix_request(1, usage.binding, &object_request);
        }
    }
    program->object_matrix_request = object_request;
    write_stage_constants(vertex_shader->reflection, vertex_states, local_usages[Direct3D11RenderProgram::VERTEX_STAGE],
                          fade_usages[Direct3D11RenderProgram::VERTEX_STAGE], pass.vertex_queue_parameters, Direct3D11RenderProgram::VERTEX_STAGE,
                          shader_flags, *program, commands, "vs", "VP_QUEUE_PARAM: EnvIndex: %d ParamIndex: %d Count: %d BufferLoc: %d\n");
    write_stage_constants(pixel_shader->reflection, pixel_states, local_usages[Direct3D11RenderProgram::PIXEL_STAGE],
                          fade_usages[Direct3D11RenderProgram::PIXEL_STAGE], pass.fragment_queue_parameters, Direct3D11RenderProgram::PIXEL_STAGE,
                          shader_flags, *program, commands, "ps", "FP_QUEUE_PARAM: EnvIndex: %d ParamIndex: %d Count: %d BufferLoc: %d\n");
    commands.native_draw.program = std::move(program);
    return true;
}

void Direct3D11Renderer::enumerate_display_modes() {
    auto& modes = display_modes();
    modes.clear();
    Microsoft::WRL::ComPtr<IDXGIFactory> factory;
    Microsoft::WRL::ComPtr<IDXGIFactory1> factory1;
    if (device == nullptr) {
        Direct3D11Library::instance().create_factory(factory, factory1);
        if (factory1 != nullptr && factory == nullptr && factory1.As(&factory) < 0) {
            factory.Reset();
        }
    } else {
        factory_of_device(factory);
    }
    if (factory == nullptr) {
        return;
    }
    Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
    if (factory->EnumAdapters(0, adapter.GetAddressOf()) < 0) {
        return;
    }
    Microsoft::WRL::ComPtr<IDXGIOutput> output;
    if (adapter->EnumOutputs(0, output.GetAddressOf()) < 0) {
        return;
    }
    UINT count = 0;
    if (output->GetDisplayModeList(DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_ENUM_MODES_INTERLACED, &count, nullptr) < 0 || count == 0) {
        return;
    }
    std::vector<DXGI_MODE_DESC> listed(count);
    if (output->GetDisplayModeList(DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_ENUM_MODES_INTERLACED, &count, listed.data()) < 0) {
        return;
    }
    modes.reserve(count);
    for (UINT index = 0; index < count; ++index) {
        auto const& mode = listed[index];
        modes.push_back({.width = mode.Width,
                         .height = mode.Height,
                         .bits_per_pixel = 0x20,
                         .refresh_rate_numerator = mode.RefreshRate.Numerator,
                         .refresh_rate_denominator = mode.RefreshRate.Denominator,
                         .flags = {}});
    }
}

std::uint32_t Direct3D11Renderer::screen_pixel_color_under_cursor() {
    PackedColor color = {.channels = 0xff000000};
    POINT cursor = {};
    if (GetCursorPos(&cursor) == 0) {
        return color.channels;
    }
    auto* const device_context_handle = GetDC(nullptr);
    if (device_context_handle == nullptr) {
        return color.channels;
    }
    auto const pixel = GetPixel(device_context_handle, cursor.x, cursor.y);
    ReleaseDC(nullptr, device_context_handle);
    color.set_red(GetRValue(pixel));
    color.set_green(GetGValue(pixel));
    color.set_blue(GetBValue(pixel));
    return color.channels;
}

void Direct3D11Renderer::invalidate_pipeline_bindings() {
    bound_index_buffer = nullptr;
    bound_shader_resources = {};
    bound_vertex_constant_buffer = nullptr;
    bound_pixel_constant_buffer = nullptr;
    bound_samplers = {};
    bound_vertex_buffers = {};
    bound_vertex_shader = nullptr;
    bound_pixel_shader = nullptr;
    bound_topology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    bound_input_layout = nullptr;
    bound_blend_state = nullptr;
}

void Direct3D11Renderer::apply_rasterizer_state() {
    rasterizer_states.apply(device.Get(), device_context.Get(), rasterizer_key);
}

void Direct3D11Renderer::apply_depth_stencil_state() {
    depth_stencil_states.apply(device.Get(), device_context.Get(), depth_stencil_key, stencil_reference);
}

void Direct3D11Renderer::apply_dirty_states() {
    if (rasterizer_dirty) {
        rasterizer_dirty = false;
        apply_rasterizer_state();
    }
    if (depth_stencil_dirty) {
        depth_stencil_dirty = false;
        apply_depth_stencil_state();
    }
}

void Direct3D11Renderer::unbind_vertex_buffer(ID3D11Buffer const* buffer) {
    if (device_context == nullptr) {
        return;
    }
    for (std::size_t slot = 0; slot < VERTEX_BUFFER_SLOT_COUNT; ++slot) {
        if (buffer == nullptr || bound_vertex_buffers[slot] != buffer) {
            continue;
        }
        ID3D11Buffer* const empty = nullptr;
        UINT const stride = 0;
        UINT const offset = 0;
        device_context->IASetVertexBuffers(static_cast<UINT>(slot), 1, &empty, &stride, &offset);
        bound_vertex_buffers[slot] = nullptr;
    }
}

void Direct3D11Renderer::unbind_index_buffer(ID3D11Buffer const* buffer) {
    if (buffer == nullptr || buffer != bound_index_buffer || device_context == nullptr) {
        return;
    }
    ++element_buffer_bind_count;
    device_context->IASetIndexBuffer(nullptr, DXGI_FORMAT_R16_UINT, 0);
}

void Direct3D11Renderer::bind_texture(std::uint32_t slot, std::uint32_t sampler_slot, ID3D11ShaderResourceView* view,
                                      Direct3D11SharedSamplerState const* sampler) {
    if (bound_shader_resources[slot] != view) {
        bound_shader_resources[slot] = view;
        device_context->PSSetShaderResources(slot, 1, &view);
        ++texture_bind_count;
    }
    if (sampler_slot == UINT32_MAX || bound_samplers[sampler_slot] == sampler) {
        return;
    }
    bound_samplers[sampler_slot] = sampler;
    auto* const state = sampler->state.Get();
    device_context->PSSetSamplers(sampler_slot, 1, &state);
}

std::int32_t Direct3D11Renderer::current_depth_bits() const {
    return current_render_target != nullptr ? current_render_target->depth_bits : default_depth_bits;
}

std::int32_t Direct3D11Renderer::current_stencil_bits() const {
    return current_render_target != nullptr ? current_render_target->stencil_bits : default_stencil_bits;
}

bool Direct3D11Renderer::supports_discard() const {
    return discard_seen_by_driver && device_context1 != nullptr;
}

void Direct3D11Renderer::apply_unused_state_resets(std::uint32_t wanted) {
    auto const changed = state_flags ^ wanted;
    if (changed == 0) {
        return;
    }
    if ((changed & CUSTOM_POLYGON_OFFSET_FLAG) != 0) {
        ASSERT((state_flags & CUSTOM_POLYGON_OFFSET_FLAG) != 0);
        state_flags -= CUSTOM_POLYGON_OFFSET_FLAG;
        rasterizer_key.depth_bias = polygon_offset_bias;
        rasterizer_key.slope_scaled_depth_bias = polygon_offset_slope;
        rasterizer_dirty = true;
    }
    if ((changed & NO_DEPTH_WRITE_FLAG) != 0) {
        ASSERT((state_flags & NO_DEPTH_WRITE_FLAG) != 0);
        state_flags -= NO_DEPTH_WRITE_FLAG;
        if (!depth_stencil_key.depth_write) {
            depth_stencil_key.depth_write = true;
            depth_stencil_dirty = true;
        }
    }
    if ((changed & STENCIL_TEST_FLAG) != 0) {
        ASSERT((state_flags & STENCIL_TEST_FLAG) != 0);
        state_flags -= STENCIL_TEST_FLAG;
        depth_stencil_key.stencil_function = D3D11_COMPARISON_ALWAYS;
        depth_stencil_key.stencil_fail_operation = D3D11_STENCIL_OP_KEEP;
        depth_stencil_key.stencil_depth_fail_operation = D3D11_STENCIL_OP_KEEP;
        depth_stencil_key.stencil_pass_operation = D3D11_STENCIL_OP_KEEP;
        depth_stencil_key.stencil_read_mask = 0xff;
        depth_stencil_key.stencil_enabled = false;
        stencil_reference = 0;
        depth_stencil_dirty = true;
    }
    if ((changed & NO_BACK_FACE_CULL_FLAG) != 0) {
        ASSERT((state_flags & NO_BACK_FACE_CULL_FLAG) != 0);
        state_flags -= NO_BACK_FACE_CULL_FLAG;
        rasterizer_key.culling_disabled = false;
        rasterizer_dirty = true;
    }
}

void Direct3D11Renderer::update_state_constants(Direct3D11RenderProgram const& program) {
    using lowlevelshader::ProgramParameterBinding;
    if (program.state_matrix_request != MatrixStateBit{}) {
        auto request = program.state_matrix_request;
        update_matrix_state(request);
    }
    if (program.state_constants.empty()) {
        return;
    }
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    auto const result = device_context->Map(state_constant_buffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    if (result < 0) {
        Direct3D11Result::check(device.Get(), result, "Cannot map constant buffer");
        return;
    }
    auto& buffer = *static_cast<Direct3D11StateBuffer*>(mapped.pData);
    for (auto const& constant : program.state_constants) {
        switch (constant.binding) {
        case ProgramParameterBinding::matrix_projection:
            buffer.projection = proj_state();
            break;
        case ProgramParameterBinding::matrix_view_projection:
            buffer.view_projection = view_proj_state();
            break;
        case ProgramParameterBinding::matrix_previous_frame_view_projection:
            buffer.previous_frame_view_projection = SceneMatrixState::instance().previous_view_projection_transposed.columns;
            break;
        case ProgramParameterBinding::matrix_view:
            buffer.view = SceneMatrixState::instance().view_state;
            break;
        case ProgramParameterBinding::eye_to_world3:
            std::memcpy(buffer.eye_to_world.data(), inverse_model_view_transposed_environment(), sizeof(buffer.eye_to_world));
            break;
        case ProgramParameterBinding::light_position:
            buffer.light_position = light_position_state();
            break;
        case ProgramParameterBinding::material_color:
            buffer.material_color = light_direction;
            break;
        case ProgramParameterBinding::material_workflow:
            buffer.material_workflow = light_color;
            break;
        case ProgramParameterBinding::clip_plane:
            buffer.clip_plane = clip_plane_state();
            break;
        case ProgramParameterBinding::ndc_to_window_coordinate_conversion:
            if (screen_texture_parameters_dirty != 0) {
                update_screen_texture_parameters();
            }
            buffer.ndc_to_window_coordinates = ScreenTextureParameters::instance().half_size_and_center;
            break;
        case ProgramParameterBinding::shadow_matrices:
            buffer.shadow_matrices = shadow_matrices_state();
            break;
        case ProgramParameterBinding::shadow_current_light_matrix:
            buffer.shadow_current_light_matrix = current_lights()[0]->transformation.columns;
            break;
        case ProgramParameterBinding::shadow_consts:
            buffer.shadow_consts = shadow_consts_state();
            break;
        case ProgramParameterBinding::shadow_hq_offsets:
            std::memcpy(buffer.shadow_hq_offsets.data(), shadow_sample_offsets_constant.data(), sizeof(buffer.shadow_hq_offsets));
            break;
        case ProgramParameterBinding::shadow_current_light_hq_offsets:
            std::memcpy(buffer.shadow_current_light_hq_offsets.data(), soft_shadow_offsets(), sizeof(buffer.shadow_current_light_hq_offsets));
            break;
        case ProgramParameterBinding::view_world_position:
            buffer.view_world_position = view_world_pos_state();
            break;
        case ProgramParameterBinding::user_vector: {
            auto const* const values = program_environment_parameters();
            for (std::int32_t index = constant.first; index < constant.first + constant.count; ++index) {
                buffer.user_global[static_cast<std::size_t>(index)] = values[index];
            }
            break;
        }
        default:
            log_error("Internal error: unknown static state binding: %d\n", static_cast<int>(constant.binding));
            Tools::intern_error("unknown static state binding in setGlobalStateParams");
        }
    }
    device_context->Unmap(state_constant_buffer.Get(), 0);
}

void Direct3D11Renderer::write_local_constants(std::vector<Direct3D11RenderProgram::LocalConstant> const& constants, std::vector<Vector4<float>>& shadow,
                                               float fade, bool& dirty) {
    using lowlevelshader::ProgramParameterBinding;
    auto const* const matrices = MatrixState::current();
    auto const write_changed = [&](Vector4<float>& destination, Vector4<float> const& value) {
        if (destination.x == value.x && destination.y == value.y && destination.z == value.z && destination.w == value.w) {
            return;
        }
        destination = value;
        dirty = true;
    };
    auto const scaled_sky_color = [&](Vector4<float>& cache, Vector3<float> const& color) {
        if (cache.w != fade) {
            cache = {.x = color.x * fade, .y = color.y * fade, .z = color.z * fade, .w = fade};
        }
        return cache;
    };
    for (auto const& constant : constants) {
        auto* const destination = shadow.data() + constant.destination;
        switch (constant.binding) {
        case ProgramParameterBinding::matrix_model_view_projection: {
            Matrix4x4<float> transposed;
            transpose_matrix4x4(matrices->view_projection, transposed);
            std::ranges::copy(transposed.columns, destination);
            dirty = true;
            break;
        }
        case ProgramParameterBinding::matrix_model_view: {
            Matrix4x4<float> transposed;
            transpose_matrix4x4(matrices->model_view, transposed);
            std::ranges::copy(transposed.columns, destination);
            dirty = true;
            break;
        }
        case ProgramParameterBinding::matrix_model_view_row: {
            auto const& columns = matrices->model_view.columns;
            *destination = {.x = columns[0].z, .y = columns[1].z, .z = columns[2].z, .w = columns[3].z};
            dirty = true;
            break;
        }
        case ProgramParameterBinding::matrix_model_view_inverse:
            std::ranges::copy(matrices->inverse_model_view_transposed.columns, destination);
            dirty = true;
            break;
        case ProgramParameterBinding::matrix_inverse_transpose:
            std::ranges::copy(matrices->inverse_model_view.columns, destination);
            dirty = true;
            break;
        case ProgramParameterBinding::matrix_model_view_inverse_transpose_row:
            *destination = matrices->inverse_model_view.columns[3];
            dirty = true;
            break;
        case ProgramParameterBinding::light_diffuse:
            write_changed(*destination, scaled_sky_color(scaled_sky_color_gain(), sky_lighting().color_gain));
            break;
        case ProgramParameterBinding::light_ambient:
            write_changed(*destination, scaled_sky_color(scaled_sky_color_base(), sky_lighting().color_base));
            break;
        case ProgramParameterBinding::ambient_mask: {
            auto const& mip = reflection_cube_map_mip_parameters();
            write_changed(*destination, {.x = fade, .y = mip.x, .z = mip.y, .w = destination->w});
            break;
        }
        default:
            log_error("Internal error: unknown state binding in setLocalStateParams: %d\n", static_cast<int>(constant.binding));
            Tools::intern_error("unknown state binding in setLocalStateParams");
        }
    }
}

void Direct3D11Renderer::write_environment_constants(std::vector<Direct3D11RenderProgram::EnvironmentConstant> const& constants,
                                                     std::vector<Vector4<float>>& shadow, GameObject const* object, bool& dirty) {
    if (constants.empty()) {
        return;
    }
    for (auto const& constant : constants) {
        std::int32_t count = 0;
        auto const* const values = program_environment_state(static_cast<std::int32_t>(constant.state), constant.parameters, object, &count);
        if (count >= 1) {
            std::memcpy(shadow.data() + constant.destination, values, static_cast<std::size_t>(count) * sizeof(Vector4<float>));
        }
    }
    dirty = true;
}

void Direct3D11Renderer::write_object_constants(Direct3D11RenderProgram const& program, GameObject const* object) {
    if (program.object_matrix_request != MatrixStateBit{}) {
        auto request = program.object_matrix_request;
        update_matrix_state(request);
    }
    auto fade = 1.0f;
    if (!instanced_drawing) {
        fade = object != nullptr ? object->sky_light_factor : default_sky_light_factor();
    }
    auto const& vertex = program.stages[Direct3D11RenderProgram::VERTEX_STAGE];
    write_local_constants(vertex.object_locals, vertex_constant_shadow, fade, vertex_constants_dirty);
    write_environment_constants(vertex.object_environment, vertex_constant_shadow, object, vertex_constants_dirty);
    auto const& pixel = program.stages[Direct3D11RenderProgram::PIXEL_STAGE];
    write_local_constants(pixel.object_locals, pixel_constant_shadow, fade, pixel_constants_dirty);
    write_environment_constants(pixel.object_environment, pixel_constant_shadow, object, pixel_constants_dirty);
}

std::shared_ptr<IndexBuffer> Direct3D11Renderer::create_index_buffer(bool pooled) {
    return std::make_shared<Direct3D11IndexBuffer>(pooled);
}

std::shared_ptr<VertexBuffer> Direct3D11Renderer::create_shader_vertex_buffer(VertexFormat const* format, VertexBufferUsage const* usage) {
    auto const usage_flags = *usage;
    return std::make_shared<Direct3D11VertexBuffer>(format, &usage_flags);
}

IntrusivePointer<RenderPassObject> Direct3D11Renderer::create_render_pass_object(RenderPassState const& state) {
    return IntrusivePointer<RenderPassObject>(new RenderPassObject(state));
}

IntrusivePointer<FrameBuffer> Direct3D11Renderer::create_frame_buffer(FrameBufferUsage usage) {
    return IntrusivePointer<FrameBuffer>(new Direct3D11FrameBuffer(usage));
}

std::unique_ptr<ReadColorPixelsCache> Direct3D11Renderer::create_pixel_buffer_object() {
    return std::make_unique<Direct3D11ReadColorPixelsCache>();
}

OwnedDynamicDraw Direct3D11Renderer::create_dynamic_draw() {
    return std::make_unique<Direct3D11DynamicDraw>();
}

std::unique_ptr<OcclusionQuery> Direct3D11Renderer::create_occlusion_query(QueryType type) {
    if (device == nullptr) {
        return {};
    }
    auto query = std::make_unique<Direct3D11OcclusionQuery>(type);
    query->create_queries(device.Get());
    if (!query->queries_valid()) {
        return {};
    }
    return query;
}

std::shared_ptr<RenderBuffer> Direct3D11Renderer::create_render_buffer(PixelFormat format, bool srgb, gui::Size const* size, std::uint8_t msaa) {
    if (!validate_render_buffer_parameters(format, srgb, size, msaa)) {
        return {};
    }
    auto const color_format = [this](bool srgb_format) {
        if (srgb_format) {
            return bgra_supported ? DXGI_FORMAT_B8G8R8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        }
        return bgra_supported ? DXGI_FORMAT_B8G8R8A8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;
    };
    auto dxgi_format = DXGI_FORMAT_UNKNOWN;
    auto depth = false;
    switch (format) {
    case PixelFormat::bgr5x1:
    case PixelFormat::bgr5a1:
    case PixelFormat::rgbx8:
    case PixelFormat::rgba8:
        dxgi_format = color_format(srgb);
        break;
    case PixelFormat::rgb10a2:
        dxgi_format = DXGI_FORMAT_R10G10B10A2_UNORM;
        break;
    case PixelFormat::rgba16_float:
        dxgi_format = DXGI_FORMAT_R16G16B16A16_FLOAT;
        break;
    case PixelFormat::r32_float:
        dxgi_format = DXGI_FORMAT_R32_FLOAT;
        break;
    case PixelFormat::rg32_float:
        dxgi_format = DXGI_FORMAT_R32G32_FLOAT;
        break;
    case PixelFormat::rgba32_float:
        dxgi_format = DXGI_FORMAT_R32G32B32A32_FLOAT;
        break;
    case PixelFormat::depth16:
        dxgi_format = DXGI_FORMAT_D16_UNORM;
        depth = true;
        break;
    case PixelFormat::depth24:
    case PixelFormat::depth24_stencil8:
        dxgi_format = DXGI_FORMAT_D24_UNORM_S8_UINT;
        depth = true;
        break;
    case PixelFormat::depth32_float:
        dxgi_format = DXGI_FORMAT_D32_FLOAT;
        depth = true;
        break;
    default:
        log_error("Unsupported RenderBuffer format: %d\n", static_cast<int>(format));
        return {};
    }
    auto quality = msaa;
    auto const samples = multisample_description(&quality);
    D3D11_TEXTURE2D_DESC const description = {
        .Width = static_cast<UINT>(size->width),
        .Height = static_cast<UINT>(size->height),
        .MipLevels = 1,
        .ArraySize = 1,
        .Format = dxgi_format,
        .SampleDesc = samples,
        .Usage = D3D11_USAGE_DEFAULT,
        .BindFlags = depth ? static_cast<UINT>(D3D11_BIND_DEPTH_STENCIL) : static_cast<UINT>(D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE),
        .CPUAccessFlags = 0,
        .MiscFlags = 0,
    };
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    HRESULT result = S_OK;
    {
        std::scoped_lock const creation_lock(creation_mutex());
        result = device->CreateTexture2D(&description, nullptr, texture.GetAddressOf());
    }
    if (result < 0) {
        log_error("Failed to create depth buffer: %s\n", Direct3D11Result::text(device.Get(), result).c_str());
        Direct3D11Result::handle_device_error(device.Get(), result);
        return {};
    }
    BitmapSize const buffer_size = {.width = size->width, .height = size->height};
    if (depth) {
        D3D11_DEPTH_STENCIL_VIEW_DESC const view_description = {
            .Format = dxgi_format,
            .ViewDimension = samples.Count < 2 ? D3D11_DSV_DIMENSION_TEXTURE2D : D3D11_DSV_DIMENSION_TEXTURE2DMS,
            .Flags = 0,
        };
        Microsoft::WRL::ComPtr<ID3D11DepthStencilView> view;
        {
            std::scoped_lock const creation_lock(creation_mutex());
            result = device->CreateDepthStencilView(texture.Get(), &view_description, view.GetAddressOf());
        }
        if (result < 0) {
            log_error("Failed to create depth stencil view: %s (Format: %d)\n", Direct3D11Result::text(device.Get(), result).c_str(),
                      static_cast<int>(dxgi_format));
            Direct3D11Result::handle_device_error(device.Get(), result);
            return {};
        }
        return std::make_shared<Direct3D11RenderBuffer>(format, &buffer_size, quality, description, texture.Get(), nullptr, view.Get());
    }
    D3D11_RENDER_TARGET_VIEW_DESC const view_description = {
        .Format = DXGI_FORMAT_UNKNOWN,
        .ViewDimension = samples.Count < 2 ? D3D11_RTV_DIMENSION_TEXTURE2D : D3D11_RTV_DIMENSION_TEXTURE2DMS,
    };
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> view;
    {
        std::scoped_lock const creation_lock(creation_mutex());
        result = device->CreateRenderTargetView(texture.Get(), &view_description, view.GetAddressOf());
    }
    if (result < 0) {
        log_error("Failed to create render target view: %s (Format: %d)\n", Direct3D11Result::text(device.Get(), result).c_str(),
                  static_cast<int>(dxgi_format));
        Direct3D11Result::handle_device_error(device.Get(), result);
        return {};
    }
    return std::make_shared<Direct3D11RenderBuffer>(format, &buffer_size, quality, description, texture.Get(), view.Get(), nullptr);
}

std::shared_ptr<Texture> Direct3D11Renderer::create_texture(std::int32_t side_count, TextureImageLevels const* sides, TextureFlag* flags,
                                                            std::uint8_t msaa) {
    auto const validation_flags = *flags;
    if (!validate_texture_parameters(side_count, sides, &validation_flags, msaa)) {
        return {};
    }
    auto const mip_levels = static_cast<UINT>(sides->count);
    ASSERT(mip_levels >= 1);
    auto pixel_format = sides->level_format(0);
    auto const requested_flags = *flags;
    auto texture_dxgi = texture_format(bgra_supported, pixel_format, flags);
    auto view_dxgi = texture_dxgi;
    if (texture_dxgi == DXGI_FORMAT_UNKNOWN) {
        log_error("createTexture: Internal Error: Invalid pixel format %s\n", pixel_format_name(pixel_format).c_str());
        return {};
    }
    auto const level_size = sides->level_size(0);
    auto const width = static_cast<std::uint32_t>(level_size.width);
    auto const height = static_cast<std::uint32_t>(level_size.height);
    auto const non_power_of_two = width == 0 || (width & (width - 1)) != 0 || height == 0 || (height & (height - 1)) != 0;
    auto const dynamic_requested = has_flag(requested_flags, TextureFlag::streaming);
    auto const filter_selection = has_flag(requested_flags, TextureFlag::point_filter | texture_filter_flags);
    auto const cube = has_flag(requested_flags, TextureFlag::cube_map);
    auto const array = has_flag(requested_flags, TextureFlag::array);
    auto render_target_requested = has_flag(requested_flags, TextureFlag::render_target);
    auto const automatic_mipmaps = has_flag(requested_flags, TextureFlag::automatic_mipmaps);
    if (has_flag(requested_flags, TextureFlag::depth_without_compare)) {
        log_error("createTexture: Depth intensity is not supported for this renderer\n");
        return {};
    }
    auto filter = texture_filter(&requested_flags);
    auto const depth = is_depth_format(pixel_format);
    if (depth) {
        if (filter >= 0) {
            filter = -1;
        }
        if (pixel_format == PixelFormat::depth16) {
            pixel_format = PixelFormat::depth24;
        } else if (pixel_format != PixelFormat::depth24 && pixel_format != PixelFormat::depth32_float) {
            log_error("createTexture: Unsupported depth texture format: %d\n", static_cast<int>(pixel_format));
        }
        texture_dxgi = DXGI_FORMAT_R24G8_TYPELESS;
        view_dxgi = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
    }
    if (non_power_of_two && filter >= 0) {
        filter = -1;
    }
    if (mip_levels < 2 && !automatic_mipmaps && filter >= 0) {
        filter = -1;
    }
    auto const generate_mipmaps = filter >= 0 && automatic_mipmaps;
    auto const multisampled = msaa >= 1 && msaa <= 0xfe;
    if (multisampled && !(filter == -2 && !generate_mipmaps)) {
        log_warning("Multisample texture must have point sampling\n");
        return {};
    }
    auto const comparison = has_flag(requested_flags, TextureFlag::depth_compare);
    D3D11_SAMPLER_DESC sampler_description = {
        .Filter = D3D11_FILTER_MIN_MAG_MIP_POINT,
        .AddressU = has_flag(requested_flags, TextureFlag::clamp_s) ? D3D11_TEXTURE_ADDRESS_CLAMP : D3D11_TEXTURE_ADDRESS_WRAP,
        .AddressV = has_flag(requested_flags, TextureFlag::clamp_t) ? D3D11_TEXTURE_ADDRESS_CLAMP : D3D11_TEXTURE_ADDRESS_WRAP,
        .AddressW = has_flag(requested_flags, TextureFlag::clamp_r) ? D3D11_TEXTURE_ADDRESS_CLAMP : D3D11_TEXTURE_ADDRESS_WRAP,
        .MipLODBias = 0,
        .MaxAnisotropy = 1,
        .ComparisonFunc = comparison ? D3D11_COMPARISON_LESS_EQUAL : D3D11_COMPARISON_NEVER,
        .BorderColor = {},
        .MinLOD = cube ? -D3D11_FLOAT32_MAX : 0.0f,
        .MaxLOD = D3D11_FLOAT32_MAX,
    };
    if (filter >= 2) {
        sampler_description.Filter = D3D11_FILTER_ANISOTROPIC;
        sampler_description.MaxAnisotropy = static_cast<UINT>(filter);
    } else if (filter == 1) {
        sampler_description.Filter = comparison ? D3D11_FILTER_COMPARISON_MIN_MAG_MIP_LINEAR : D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    } else if (filter == 0 || filter == -1) {
        sampler_description.Filter = comparison ? D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT : D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    } else {
        sampler_description.Filter = comparison ? D3D11_FILTER_COMPARISON_MIN_MAG_MIP_POINT : D3D11_FILTER_MIN_MAG_MIP_POINT;
    }
    auto const sampler = Direct3D11SharedSamplerState::obtain(sampler_description, !filter_selection && filter >= 0);
    D3D11_TEXTURE2D_DESC description = {
        .Width = width,
        .Height = height,
        .MipLevels = mip_levels,
        .ArraySize = 1,
        .Format = texture_dxgi,
        .SampleDesc = {.Count = 1, .Quality = 0},
        .Usage = D3D11_USAGE_DEFAULT,
        .BindFlags = D3D11_BIND_SHADER_RESOURCE,
        .CPUAccessFlags = 0,
        .MiscFlags = 0,
    };
    if (generate_mipmaps) {
        description.MiscFlags |= D3D11_RESOURCE_MISC_GENERATE_MIPS;
        render_target_requested = true;
    }
    auto staged = false;
    if (depth) {
        description.BindFlags |= D3D11_BIND_DEPTH_STENCIL;
    } else if (render_target_requested) {
        description.BindFlags |= D3D11_BIND_RENDER_TARGET;
    } else if (dynamic_requested && !array) {
        staged = true;
    } else {
        description.Usage = D3D11_USAGE_IMMUTABLE;
    }
    if (cube) {
        ASSERT(side_count == 6);
        description.ArraySize = 6;
        description.MiscFlags |= D3D11_RESOURCE_MISC_TEXTURECUBE;
    } else if (array) {
        description.ArraySize = static_cast<UINT>(side_count);
    }
    auto texture_msaa = msaa;
    description.SampleDesc = multisample_description(&texture_msaa);
    auto const* const first_level = sides->levels[0].get();
    auto const has_initial_data = first_level != nullptr && first_level->data() != nullptr && first_level->format != PixelFormat::none;
    std::vector<D3D11_SUBRESOURCE_DATA> initial_data;
    std::vector<std::unique_ptr<TextureImage>> converted_images;
    if (has_initial_data) {
        initial_data.resize(static_cast<std::size_t>(mip_levels) * static_cast<std::size_t>(side_count));
        for (std::int32_t side = 0; side < side_count; ++side) {
            for (UINT level = 0; level < mip_levels; ++level) {
                auto const* const image = sides[side].levels[level].get();
                if (image == nullptr || image->data() == nullptr) {
                    continue;
                }
                auto& converted = converted_images.emplace_back(std::make_unique<TextureImage>());
                initial_data[static_cast<std::size_t>(side) * mip_levels + level] = subresource_data(image, texture_dxgi, converted.get());
            }
        }
    } else if (generate_mipmaps) {
        description.MipLevels = 0;
    }
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    HRESULT result = S_OK;
    {
        std::scoped_lock const creation_lock(creation_mutex());
        result = device->CreateTexture2D(&description, initial_data.empty() ? nullptr : initial_data.data(), texture.GetAddressOf());
    }
    if (result < 0) {
        log_detail("Width: %d, Height: %d, PixelFormat: %s, Flags: %d, MSAA: %d\n", static_cast<int>(width), static_cast<int>(height),
                   pixel_format_name(sides->level_format(0)).c_str(), static_cast<int>(*flags), static_cast<int>(texture_msaa));
        Direct3D11Result::check(device.Get(), result, "Failed to create texture");
    }
    converted_images.clear();
    if (texture == nullptr) {
        return {};
    }
    D3D11_SHADER_RESOURCE_VIEW_DESC view_description = {};
    auto custom_view = false;
    if (cube) {
        view_description.Format = view_dxgi;
        view_description.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE;
        view_description.TextureCube = {.MostDetailedMip = 0, .MipLevels = description.MipLevels};
        custom_view = true;
    } else if (array) {
        view_description.Format = view_dxgi;
        view_description.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
        view_description.Texture2DArray = {.MostDetailedMip = 0, .MipLevels = description.MipLevels, .FirstArraySlice = 0, .ArraySize = description.ArraySize};
        custom_view = true;
    } else if (view_dxgi != texture_dxgi) {
        view_description.Format = view_dxgi;
        view_description.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        view_description.Texture2D = {.MostDetailedMip = 0, .MipLevels = 1};
        custom_view = true;
    }
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
    {
        std::scoped_lock const creation_lock(creation_mutex());
        result = device->CreateShaderResourceView(texture.Get(), custom_view ? &view_description : nullptr, view.GetAddressOf());
    }
    Direct3D11Result::check(device.Get(), result, "Cannot create shader resource view");
    std::array<Microsoft::WRL::ComPtr<ID3D11Texture2D>, Direct3D11Texture::STAGING_TEXTURE_COUNT> staging;
    if (staged) {
        auto staging_description = description;
        staging_description.Usage = D3D11_USAGE_STAGING;
        staging_description.BindFlags = 0;
        staging_description.CPUAccessFlags = D3D11_CPU_ACCESS_READ | D3D11_CPU_ACCESS_WRITE;
        staging_description.MiscFlags = 0;
        for (auto& entry : staging) {
            {
                std::scoped_lock const creation_lock(creation_mutex());
                result = device->CreateTexture2D(&staging_description, nullptr, entry.GetAddressOf());
            }
            Direct3D11Result::check(device.Get(), result, nullptr);
        }
    }
    if (sampler == nullptr || view == nullptr) {
        return {};
    }
    if (texture_msaa >= 1 && texture_msaa <= 0xfe) {
        *flags |= TextureFlag::multisample;
    }
    auto const texture_flags = *flags;
    return std::make_shared<Direct3D11Texture>(&level_size, pixel_format, &texture_flags, texture_msaa, description, texture.Get(), sampler, view.Get(),
                                               staging, is_bgra_format(texture_dxgi));
}

D3D11_SUBRESOURCE_DATA Direct3D11Renderer::subresource_data(TextureImage const* image, DXGI_FORMAT format, TextureImage* converted) {
    auto target = PixelFormat::none;
    switch (format) {
    case DXGI_FORMAT_R32G32B32A32_FLOAT:
        target = PixelFormat::rgba32_float;
        break;
    case DXGI_FORMAT_R32G32_FLOAT:
        target = PixelFormat::rg32_float;
        break;
    case DXGI_FORMAT_R8G8B8A8_TYPELESS:
    case DXGI_FORMAT_R8G8B8A8_UNORM:
    case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
    case DXGI_FORMAT_R8G8B8A8_UINT:
    case DXGI_FORMAT_R8G8B8A8_SNORM:
    case DXGI_FORMAT_R8G8B8A8_SINT:
        target = PixelFormat::rgba8;
        break;
    case DXGI_FORMAT_R32_FLOAT:
        target = PixelFormat::r32_float;
        break;
    case DXGI_FORMAT_R8G8_UNORM:
        target = PixelFormat::rg8;
        break;
    case DXGI_FORMAT_R16_TYPELESS:
    case DXGI_FORMAT_R16_UNORM:
    case DXGI_FORMAT_R16_UINT:
    case DXGI_FORMAT_R16_SNORM:
    case DXGI_FORMAT_R16_SINT:
        target = PixelFormat::r16;
        break;
    case DXGI_FORMAT_R8_TYPELESS:
    case DXGI_FORMAT_R8_UNORM:
    case DXGI_FORMAT_R8_UINT:
    case DXGI_FORMAT_R8_SNORM:
    case DXGI_FORMAT_R8_SINT:
        target = PixelFormat::r8;
        break;
    case DXGI_FORMAT_BC1_TYPELESS:
    case DXGI_FORMAT_BC1_UNORM:
    case DXGI_FORMAT_BC1_UNORM_SRGB:
        target = PixelFormat::dxt1;
        break;
    case DXGI_FORMAT_BC2_TYPELESS:
    case DXGI_FORMAT_BC2_UNORM:
    case DXGI_FORMAT_BC2_UNORM_SRGB:
        target = PixelFormat::dxt3;
        break;
    case DXGI_FORMAT_BC3_TYPELESS:
    case DXGI_FORMAT_BC3_UNORM:
    case DXGI_FORMAT_BC3_UNORM_SRGB:
        target = PixelFormat::dxt5;
        break;
    case DXGI_FORMAT_BC4_UNORM:
        target = PixelFormat::bc4;
        break;
    case DXGI_FORMAT_BC5_UNORM:
        target = PixelFormat::bc5;
        break;
    case DXGI_FORMAT_B8G8R8A8_UNORM:
    case DXGI_FORMAT_B8G8R8A8_TYPELESS:
    case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
        target = PixelFormat::bgra8;
        break;
    default: {
        std::string message;
        format_text(message, "convertToSubresourceData: Unsupported dxgi dst format: %d (w=%d h=%d)", static_cast<int>(format), image->size.width,
                    image->size.height);
        throw RuntimeException(message, true);
    }
    }
    convert_image_formats(image->format, image->size.width, image->size.height, target, image->data(), image->pitch, image->data_size, converted, true);
    D3D11_SUBRESOURCE_DATA data = {.pSysMem = converted->data(), .SysMemPitch = 0, .SysMemSlicePitch = 0};
    ASSERT(data.pSysMem != nullptr);
    data.SysMemPitch = static_cast<UINT>(converted->pitch);
    return data;
}

DXGI_FORMAT Direct3D11Renderer::texture_format(bool bgra, PixelFormat format, TextureFlag const* flags) {
    auto const srgb = has_flag(*flags, TextureFlag::srgb);
    switch (format) {
    case PixelFormat::r8:
        return DXGI_FORMAT_R8_UNORM;
    case PixelFormat::rg8:
        return DXGI_FORMAT_R8G8_UNORM;
    case PixelFormat::r16:
        return DXGI_FORMAT_R16_UNORM;
    case PixelFormat::bgr5a1:
        return DXGI_FORMAT_UNKNOWN;
    case PixelFormat::rgbx8:
    case PixelFormat::rgba8:
    case PixelFormat::bgra8:
        if (srgb) {
            return bgra ? DXGI_FORMAT_B8G8R8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        }
        return bgra ? DXGI_FORMAT_B8G8R8A8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;
    case PixelFormat::rgb10a2:
        return DXGI_FORMAT_R10G10B10A2_UNORM;
    case PixelFormat::rg16_float:
        return DXGI_FORMAT_R16G16_FLOAT;
    case PixelFormat::rgba16_float:
        return DXGI_FORMAT_R16G16B16A16_FLOAT;
    case PixelFormat::r32_float:
        return DXGI_FORMAT_R32_FLOAT;
    case PixelFormat::rg32_float:
        return DXGI_FORMAT_R32G32_FLOAT;
    case PixelFormat::rgba32_float:
        return DXGI_FORMAT_R32G32B32A32_FLOAT;
    case PixelFormat::depth16:
        return DXGI_FORMAT_D16_UNORM;
    case PixelFormat::depth24:
    case PixelFormat::depth24_stencil8:
        return DXGI_FORMAT_D24_UNORM_S8_UINT;
    case PixelFormat::depth32_float:
        return DXGI_FORMAT_D32_FLOAT;
    case PixelFormat::dxt1:
    case PixelFormat::dxt1a:
        return srgb ? DXGI_FORMAT_BC1_UNORM_SRGB : DXGI_FORMAT_BC1_UNORM;
    case PixelFormat::dxt3:
        return srgb ? DXGI_FORMAT_BC2_UNORM_SRGB : DXGI_FORMAT_BC2_UNORM;
    case PixelFormat::dxt5:
        return srgb ? DXGI_FORMAT_BC3_UNORM_SRGB : DXGI_FORMAT_BC3_UNORM;
    case PixelFormat::bc4:
        return DXGI_FORMAT_BC4_UNORM;
    case PixelFormat::bc5:
        return DXGI_FORMAT_BC5_UNORM;
    default:
        return DXGI_FORMAT_UNKNOWN;
    }
}

std::int8_t Direct3D11Renderer::texture_filter(TextureFlag const* flags) {
    auto const value = *flags;
    if (has_flag(value, TextureFlag::point_filter)) {
        return -2;
    }
    auto* const renderer = Renderer::instance();
    auto const automatic_mipmaps = renderer->get_boolean(RendererBoolean::automatic_mipmaps) && has_flag(value, TextureFlag::automatic_mipmaps);
    if (!has_flag(value, TextureFlag::mipmaps) && !automatic_mipmaps) {
        return -1;
    }
    if (has_flag(value, TextureFlag::anisotropic_filter)) {
        std::int32_t anisotropy = 0;
        renderer->get_integer(RendererInteger::maximum_anisotropy, &anisotropy);
        return anisotropy > 1 ? static_cast<std::int8_t>(anisotropy) : std::int8_t{1};
    }
    if (!has_flag(value, TextureFlag::bilinear_filter | TextureFlag::trilinear_filter)) {
        return static_cast<std::int8_t>(texture_anisotropy_value());
    }
    return has_flag(value, TextureFlag::trilinear_filter) ? std::int8_t{1} : std::int8_t{0};
}

void Direct3D11Renderer::depth_stencil_bits(DXGI_FORMAT format, std::int32_t* depth_bits, std::int32_t* stencil_bits) {
    switch (format) {
    case DXGI_FORMAT_D32_FLOAT_S8X24_UINT:
        *depth_bits = 0x20;
        *stencil_bits = 8;
        return;
    case DXGI_FORMAT_D32_FLOAT:
        *depth_bits = 0x20;
        *stencil_bits = 0;
        return;
    case DXGI_FORMAT_R24G8_TYPELESS:
    case DXGI_FORMAT_D24_UNORM_S8_UINT:
    case DXGI_FORMAT_R24_UNORM_X8_TYPELESS:
        *depth_bits = 0x18;
        *stencil_bits = 8;
        return;
    case DXGI_FORMAT_D16_UNORM:
        *depth_bits = 0x10;
        *stencil_bits = 0;
        return;
    default:
        *depth_bits = 0;
        *stencil_bits = 0;
        return;
    }
}

bool Direct3D11Renderer::is_bgra_format(DXGI_FORMAT format) {
    switch (format) {
    case DXGI_FORMAT_B5G6R5_UNORM:
    case DXGI_FORMAT_B5G5R5A1_UNORM:
    case DXGI_FORMAT_B8G8R8A8_UNORM:
    case DXGI_FORMAT_B8G8R8X8_UNORM:
    case DXGI_FORMAT_B8G8R8A8_TYPELESS:
    case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
    case DXGI_FORMAT_B8G8R8X8_TYPELESS:
    case DXGI_FORMAT_B8G8R8X8_UNORM_SRGB:
        return true;
    default:
        return false;
    }
}

}
