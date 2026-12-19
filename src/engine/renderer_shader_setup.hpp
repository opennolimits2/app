#pragma once

#include "engine/pass_light_type.hpp"
#include "engine/render_program.hpp"
#include "engine/render_target_attachment_bit.hpp"
#include "engine/shader_flag.hpp"
#include "engine/shader_setup_pass.hpp"
#include "engine/sort_order.hpp"
#include "engine/vertex_elements.hpp"
#include "engine/vertex_format.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct RenderPass;
struct VertexBufferBindSetup;

struct RendererShaderSetup {
    static constexpr std::uint16_t all_stages = 0xffff;

    ShaderFlag flags{};
    std::uint32_t cutout_count = 0;
    std::uint16_t enabled_stages = all_stages;
    VertexFormat vertex_format;
    VertexElements vertex_elements;
    SortOrder sort_order = SortOrder::opaque;
    std::vector<ShaderSetupPass> passes;
    std::vector<std::shared_ptr<void>> resources;

    void add_resource(std::shared_ptr<void> const& resource);
    void reserve_passes(std::size_t count);
    ShaderSetupPass* add_pass(std::int32_t const* attribute_arrays, std::int8_t const* instance_attributes);
    void remove_last_pass();
    void shrink_to_fit();
    bool equals(RendererShaderSetup const& other) const;
};

}
