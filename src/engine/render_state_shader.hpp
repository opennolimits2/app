#pragma once

#include "engine/csv_helper.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/shader_defines.hpp"
#include "engine/shader_source.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <type_traits>

namespace engine {


template <typename ConfigureDefines = std::nullptr_t>
bool create_render_state_shader(std::shared_ptr<Shader>& shader,JobState& job, char const* shader_path,
                                char const* failure_message, ConfigureDefines const& configure_defines = nullptr) {
    auto const material = Material::create();
    {
        FilePath const path(shader_path);
        auto source = load_shader_source(job, path, nullptr);
        material->set_shader_source_moved(source);
    }
    std::optional<ShaderDefineSet> defines;
    if constexpr (!std::is_null_pointer_v<ConfigureDefines>) {
        defines.emplace();
        configure_defines(*defines);
    }
    {
        FilePath const directory{};
        auto flags = ShaderFlag::screen_space;
        shader = create_material_shader(job, material.get(), directory, defines ? &*defines : nullptr, &flags, 0);
    }
    if (shader != nullptr) {
        return true;
    }
    job.add_error(failure_message);
    return false;
}

}
