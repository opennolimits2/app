#include "engine/renderer_shader_setup.hpp"

#include "engine/material_shader.hpp"
#include "engine/render_program.hpp"
#include "engine/shared_resource.hpp"
#include "engine/universal_render_program.hpp"
#include "engine/vertex_buffer_bind_setup.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
namespace {
bool resources_equal(void* resource, void* other) {
    return static_cast<SharedResource const*>(resource)->equals(static_cast<SharedResource const*>(other));
}
}

bool RendererShaderSetup::equals(RendererShaderSetup const& other) const {
    if (this == &other) {
        return true;
    }
    auto const pass_count = passes.size();
    if (pass_count != other.passes.size()) {
        return false;
    }
    auto const resource_count = resources.size();
    if (resource_count != other.resources.size()) {
        return false;
    }
    if (flags != other.flags || enabled_stages != other.enabled_stages || sort_order != other.sort_order ||
        cutout_count != other.cutout_count) {
        return false;
    }
    if (!vertex_elements.equals(other.vertex_elements) || !vertex_format.equals(other.vertex_format)) {
        return false;
    }
    for (std::size_t index = 0; index < resource_count; ++index) {
        if (!resources_equal(resources[index].get(), other.resources[index].get())) {
            return false;
        }
    }
    for (std::size_t index = 0; index < pass_count; ++index) {
        auto const& pass = passes[index];
        auto const& other_pass = other.passes[index];
        if (pass.state_flags != other_pass.state_flags || pass.pass_flags != other_pass.pass_flags || pass.light_type != other_pass.light_type ||
            pass.bind_setup.get() != other_pass.bind_setup.get() || pass.commands != other_pass.commands) {
            return false;
        }
    }
    return true;
}

void RendererShaderSetup::add_resource(std::shared_ptr<void> const& resource) {
    if (resource == nullptr) {
        return;
    }
    for (auto const& entry : resources) {
        if (entry.get() == resource.get()) {
            return;
        }
    }
    resources.push_back(resource);
}

void RendererShaderSetup::reserve_passes(std::size_t count) {
    passes.reserve(count);
}

ShaderSetupPass* RendererShaderSetup::add_pass(std::int32_t const* attribute_arrays, std::int8_t const* instance_attributes) {
    constexpr std::size_t ATTRIBUTE_ARRAY_COUNT = 16;
    constexpr std::size_t INSTANCE_ATTRIBUTE_COUNT = 6;
    auto& pass = passes.emplace_back();
    auto const bind_setup = std::make_shared<VertexBufferBindSetup>();
    auto& setup = *bind_setup;
    if (attribute_arrays != nullptr) {
        for (std::size_t attribute = 0; attribute < ATTRIBUTE_ARRAY_COUNT; ++attribute) {
            auto const array = attribute_arrays[attribute];
            if (array == -1) {
                continue;
            }
            setup.attribute_mask = setup.attribute_mask | (1u << attribute);
            auto const index = setup.binding_count;
            setup.bindings[index] = {.array = static_cast<std::uint8_t>(array), .attribute = static_cast<std::uint8_t>(attribute)};
            setup.binding_count = static_cast<std::uint8_t>(index + 1);
        }
    }
    for (std::size_t index = 0; index < INSTANCE_ATTRIBUTE_COUNT; ++index) {
        auto const attribute = static_cast<std::uint8_t>(instance_attributes[index]);
        setup.instance_attributes[index] = attribute;
        if (attribute != UINT8_MAX) {
            setup.attribute_mask = setup.attribute_mask | (1u << (attribute & 0x1f));
        }
    }
    pass.bind_setup = VertexBufferBindSetup::unique(bind_setup);
    return &pass;
}

void RendererShaderSetup::remove_last_pass() {
    if (passes.empty()) {
        return;
    }
    passes.pop_back();
}

void RendererShaderSetup::shrink_to_fit() {
    passes.shrink_to_fit();
    resources.shrink_to_fit();
}
}
