#include "nolimits/material_cache.hpp"

#include "engine/allege.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/material_shader.hpp"
#include "engine/renderer.hpp"
#include "engine/shader_program.hpp"
#include "engine/shared_resource.hpp"
#include "engine/shared_resource_class.hpp"
#include "engine/string_tools.hpp"
#include "engine/texture_load_options.hpp"
#include "nolimits/scene_object.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>


namespace nolimits {

namespace {

constexpr std::uint32_t extended_options_added_flag = 0x80;

}

std::shared_ptr<engine::ShaderProgram> load_nl2_material_shader_program(engine::JobState& job, engine::FilePath const& path, bool extended_options) {
    std::shared_ptr<engine::ShaderProgram> result;
    auto extension = path.extension();
    engine::to_lower(extension);
    if (extension != ".nl2mat") {
        return result;
    }
    result = engine::make_shader_program();
    if (!result->load(job, path)) {
        result.reset();
    }
    if (extended_options) {
        result->extended_options |= extended_options_added_flag;
    }
    return result;
}

std::shared_ptr<engine::ShaderProgram> load_shader_program(void* material_loader, engine::FilePath const& path, bool extended_options) {
    auto& job = *static_cast<engine::JobState*>(material_loader);
    std::shared_ptr<engine::ShaderProgram> result;
    std::vector<engine::FilePath> visited_paths;
    std::vector<std::string> errors;
    engine::FilePath current_path = path;
    engine::FilePath fallback_path;
    std::string current_text;
    std::string fallback_text;
    for (;;) {
        errors.clear();
        result = load_nl2_material_shader_program(job, current_path, extended_options);
        auto* const program = result.get();
        if (program != nullptr) {
            auto* const renderer = engine::Renderer::instance();
            if (renderer->validate_shader_program(program, errors)) {
                renderer->prepare_shader_program(program);
                return result;
            }
            visited_paths.push_back(current_path);
            if (!program->fallback.text.empty()) {
                fallback_path.assign(program->fallback);
                auto const cycle = std::find_if(visited_paths.begin(), visited_paths.end(), [&](engine::FilePath const& visited) {
                    return visited.text == fallback_path.text;
                });
                if (cycle == visited_paths.end()) {
                    result.reset();
                    current_path.assign(fallback_path);
                    continue;
                }
                current_path.get_text(current_text);
                fallback_path.get_text(fallback_text);
                engine::add_job_warning_formatted(job, "%s: Recursive fallback path chain: '%s", current_text.c_str(), fallback_text.c_str());
            }
        }
        current_path.get_text(current_text);
        for (auto const& error : errors) {
            engine::add_job_warning_formatted(job, "%s: %s", current_text.c_str(), error.c_str());
        }
        if (program == nullptr) {
            result.reset();
            result.reset();
            return result;
        }
        engine::add_job_warning_formatted(job, "%s: No fallback shader possible, shader will be disabled", current_text.c_str());
        program->reset_with_default_options();
        return result;
    }
}

}
