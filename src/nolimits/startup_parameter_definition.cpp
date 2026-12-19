#include "nolimits/startup_parameter_definition.hpp"

#include "engine/utf8_path.hpp"
#include "nolimits/startup_parameters.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace nolimits {

namespace {

using Lifetime = StartupParameterDefinition::Lifetime;
using ValueForm = StartupParameterDefinition::ValueForm;

constexpr std::array DEFINITIONS = {
    StartupParameterDefinition{
        .name = "-NSDocumentRevisionsDebugMode",
        .value_form = ValueForm::separate,
        .lifetime = Lifetime::once,
        .apply = [](StartupParameters&, char const*) {},
    },
    StartupParameterDefinition{
        .name = "--timedemo",
        .alias = "-t",
        .apply = [](StartupParameters& parameters, char const*) { parameters.timedemo = true; },
    },
    StartupParameterDefinition{
        .name = "--dev",
        .apply = [](StartupParameters& parameters, char const*) { parameters.developer = true; },
    },
    StartupParameterDefinition{
        .name = "--multigpu",
        .apply = [](StartupParameters& parameters, char const*) { parameters.multi_gpu = MultiGpuOption::multi_gpu; },
    },
    StartupParameterDefinition{
        .name = "--nomultigpudetection",
        .apply = [](StartupParameters& parameters, char const*) { parameters.multi_gpu = MultiGpuOption::no_detection; },
    },
    StartupParameterDefinition{
        .name = "--nonativeconsole",
        .apply = [](StartupParameters& parameters, char const*) { parameters.no_native_console = true; },
    },
    StartupParameterDefinition{
        .name = "--telemetry",
        .apply = [](StartupParameters& parameters, char const*) { parameters.telemetry = true; },
    },
    StartupParameterDefinition{
        .name = "--telemetryport",
        .value_form = ValueForm::separate_or_inline,
        .apply =
            [](StartupParameters& parameters, char const* value) {
                std::uint32_t port = 0;
                if (std::sscanf(value, "%u", &port) == 1 && port >= 1024 && port <= UINT16_MAX) {
                    parameters.telemetry_port = static_cast<std::uint16_t>(port);
                }
            },
    },
    StartupParameterDefinition{
        .name = "--nodirectwrite",
        .apply = [](StartupParameters& parameters, char const*) { parameters.no_direct_write = true; },
    },
    StartupParameterDefinition{
        .name = "--openpark",
        .value_form = ValueForm::separate,
        .lifetime = Lifetime::once,
        .apply =
            [](StartupParameters& parameters, char const* value) {
                parameters.open_park = true;
                parameters.open_file_from_finder = false;
                parameters.open_park_path.assign(value);
            },
    },
    StartupParameterDefinition{
        .name = "--openfile_from_finder",
        .value_form = ValueForm::separate,
        .lifetime = Lifetime::once,
        .apply =
            [](StartupParameters& parameters, char const* value) {
                parameters.open_park = true;
                parameters.open_file_from_finder = true;
                parameters.open_park_path.assign(value);
            },
    },
    StartupParameterDefinition{
        .name = "--base",
        .value_form = ValueForm::separate,
        .apply = [](StartupParameters& parameters, char const* value) { parameters.base_directory.set_native_text(std::filesystem::absolute(engine::utf8_path(value))); },
    },
    StartupParameterDefinition{
        .name = "--data",
        .value_form = ValueForm::separate,
        .apply = [](StartupParameters& parameters, char const* value) { parameters.data_directories.emplace_back().set_native_text(std::filesystem::absolute(engine::utf8_path(value))); },
    },
    StartupParameterDefinition{
        .name = "--help",
        .value_form = ValueForm::separate,
        .apply = [](StartupParameters& parameters, char const* value) { parameters.help_directory.set_native_text(std::filesystem::absolute(engine::utf8_path(value))); },
    },
    StartupParameterDefinition{
        .name = "--openpaused",
        .lifetime = Lifetime::once,
        .apply = [](StartupParameters& parameters, char const*) { parameters.open_paused = true; },
    },
    StartupParameterDefinition{
        .name = "--d3d11",
        .lifetime = Lifetime::renderer_choice,
        .apply = [](StartupParameters& parameters, char const*) { parameters.renderer_type = engine::RendererBackend::direct3d_11; },
    },
    StartupParameterDefinition{
        .name = "--vulkan",
        .lifetime = Lifetime::renderer_choice,
        .apply = [](StartupParameters& parameters, char const*) { parameters.renderer_type = engine::RendererBackend::vulkan; },
    },
    StartupParameterDefinition{
        .name = "--opengl",
        .lifetime = Lifetime::renderer_choice,
        .apply = [](StartupParameters& parameters, char const*) { parameters.renderer_type = engine::RendererBackend::opengl; },
    },
    StartupParameterDefinition{
        .name = "--novr",
        .apply = [](StartupParameters& parameters, char const*) { parameters.vr_mode = VirtualRealityMode::disabled; },
    },
    StartupParameterDefinition{
        .name = "--vr",
        .apply =
            [](StartupParameters& parameters, char const*) {
                parameters.vr_mode = VirtualRealityMode::forced;
                parameters.stereo_3d = false;
            },
    },
    StartupParameterDefinition{
        .name = "--oculusvr",
        .apply =
            [](StartupParameters& parameters, char const*) {
                parameters.vr_mode = VirtualRealityMode::forced;
                parameters.stereo_3d = false;
                parameters.oculus_vr = true;
            },
    },
    StartupParameterDefinition{
        .name = "--openvr",
        .apply =
            [](StartupParameters& parameters, char const*) {
                parameters.vr_mode = VirtualRealityMode::forced;
                parameters.stereo_3d = false;
                parameters.open_vr = true;
            },
    },
    StartupParameterDefinition{
        .name = "--openxr",
        .apply =
            [](StartupParameters& parameters, char const*) {
                parameters.vr_mode = VirtualRealityMode::forced;
                parameters.stereo_3d = false;
                parameters.open_xr = true;
            },
    },
    StartupParameterDefinition{
        .name = "--stereo3d",
        .apply =
            [](StartupParameters& parameters, char const*) {
                parameters.stereo_3d = true;
                parameters.vr_mode = VirtualRealityMode::disabled;
            },
    },
    StartupParameterDefinition{
        .name = "--openglprofilefull",
        .apply = [](StartupParameters& parameters, char const*) { parameters.opengl_profile_full = true; },
    },
    StartupParameterDefinition{
        .name = "--openglprofilecheckerror",
        .apply = [](StartupParameters& parameters, char const*) { parameters.opengl_profile_check_error = true; },
    },
    StartupParameterDefinition{
        .name = "--openglchecktextureerror",
        .apply = [](StartupParameters& parameters, char const*) { parameters.opengl_check_texture_error = true; },
    },
};

}

StartupParameterDefinition::Match StartupParameterDefinition::match(std::vector<std::string> const& arguments, std::size_t index) {
    std::string_view const argument = arguments[index];
    for (auto const& definition : DEFINITIONS) {
        if (argument == definition.name || (!definition.alias.empty() && argument == definition.alias)) {
            if (definition.value_form == ValueForm::none) {
                return {.definition = &definition};
            }
            if (index + 1 < arguments.size()) {
                return {.definition = &definition, .value = arguments[index + 1].c_str(), .argument_count = 2};
            }
            return {};
        }
        if (definition.value_form == ValueForm::separate_or_inline && argument.starts_with(definition.name) && argument.substr(definition.name.size()).starts_with('=')) {
            return {.definition = &definition, .value = arguments[index].c_str() + definition.name.size() + 1};
        }
    }
    return {};
}

}
