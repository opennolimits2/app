#pragma once

#include "engine/dx11/direct3d11.hpp"
#include "engine/dynamic_draw.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
struct VertexBufferBindSetup;
}

namespace engine::dx11 {

struct Direct3D11RendererContext;
struct SharedDirect3D11InputLayout;

struct Direct3D11DynamicDraw : DynamicDraw {
    static constexpr std::size_t VERTEX_BUFFER_COUNT = 4;
    static constexpr std::uint32_t MINIMUM_STORAGE_LIMIT = 0x40000;
    static constexpr std::size_t INPUT_LAYOUT_CACHE_SIZE = 0x40;
    static constexpr std::uint32_t MAXIMUM_ATTRIBUTES = 6;

    struct InputLayoutEntry {
        std::shared_ptr<VertexBufferBindSetup> bind_setup;
        std::shared_ptr<SharedDirect3D11InputLayout> input_layout;
        DynamicVertexFlag vertex_flags{};
    };

    std::uint32_t write_offset = 0;
    std::int32_t vertex_buffer_index = 0;
    std::array<Microsoft::WRL::ComPtr<ID3D11Buffer>, VERTEX_BUFFER_COUNT> vertex_buffers;
    std::array<Microsoft::WRL::ComPtr<ID3D11Query>, VERTEX_BUFFER_COUNT> event_queries;
    Microsoft::WRL::ComPtr<ID3D11Buffer> quad_index_buffer;
    Microsoft::WRL::ComPtr<ID3D11Buffer> sequential_index_buffer;
    std::array<InputLayoutEntry, INPUT_LAYOUT_CACHE_SIZE> input_layouts;

    Direct3D11DynamicDraw();
    ~Direct3D11DynamicDraw() override;
    void begin_primitives(DynamicPrimitiveType primitive) override;
    void end_primitives() override;

    bool set_primitive_mode(DynamicPrimitiveType primitive);
    std::uint64_t draw(Direct3D11RendererContext const* context, std::shared_ptr<VertexBufferBindSetup> const& bind_setup);
    std::shared_ptr<SharedDirect3D11InputLayout> input_layout_for(std::shared_ptr<VertexBufferBindSetup> const& bind_setup);
    std::shared_ptr<SharedDirect3D11InputLayout> create_input_layout(VertexBufferBindSetup const& bind_setup) const;
    std::uint64_t draw_indexed_chunks(Direct3D11RendererContext const* context, std::uint64_t primitives, std::uint64_t indices_per_primitive) const;
};

}
