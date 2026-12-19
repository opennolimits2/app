#include "engine/vulkan/vulkan_spirv_compiler.hpp"

#include <SPIRV/GlslangToSpv.h>
#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>

#include <mutex>

namespace engine::vulkan {

void VulkanSpirvCompiler::initialize_process() {
    static std::once_flag initialized;
    std::call_once(initialized, [] { glslang::InitializeProcess(); });
}

std::optional<std::vector<std::uint32_t>> VulkanSpirvCompiler::compile(VkShaderStageFlagBits stage, std::string_view source, std::string& messages) {
    initialize_process();
    auto const language = stage == VK_SHADER_STAGE_VERTEX_BIT ? EShLangVertex : EShLangFragment;
    glslang::TShader shader(language);
    char const* const text = source.data();
    auto const length = static_cast<int>(source.size());
    shader.setStringsWithLengths(&text, &length, 1);
    shader.setEnvInput(glslang::EShSourceGlsl, language, glslang::EShClientVulkan, 100);
    shader.setEnvClient(glslang::EShClientVulkan, glslang::EShTargetVulkan_1_3);
    shader.setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_3);
    auto const rules = static_cast<EShMessages>(EShMsgSpvRules | EShMsgVulkanRules);
    if (!shader.parse(GetDefaultResources(), 450, false, rules)) {
        messages = shader.getInfoLog();
        return std::nullopt;
    }
    glslang::TProgram program;
    program.addShader(&shader);
    if (!program.link(rules)) {
        messages = program.getInfoLog();
        return std::nullopt;
    }
    std::vector<unsigned int> words;
    glslang::SpvOptions options = {};
    glslang::GlslangToSpv(*program.getIntermediate(language), words, &options);
    return std::vector<std::uint32_t>(words.begin(), words.end());
}

}
