#include "nolimits/park.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/shader_program.hpp"
#include "engine/vector.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/terrain_layer_values.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace nolimits {
namespace {
constexpr std::int32_t no_tex_unit = -1;
constexpr float layer_material_shininess = 127.0f;
constexpr std::string_view file_name_forbidden_characters = std::string_view("\0\t\n\r\"$'*/<>?\\", 13);
}

void Park::export_terrain_layer_material(std::int32_t layer_index) {
    auto const* const owner_terrain = terrain.get();
    if (owner_terrain == nullptr) {
        engine::log_leveled(engine::LogLevel::error, "%s\n", "Park has no terrain");
        return;
    }
    if (layer_index < 0 || layer_index >= owner_terrain->layer_count) {
        engine::log_leveled(engine::LogLevel::error, "%s\n", "Invalid terrain layer index");
        return;
    }
    ASSERT(layer_index < static_cast<std::int32_t>(owner_terrain->texture_layers.size()));
    auto const& layer = owner_terrain->texture_layers[static_cast<std::size_t>(layer_index)];
    auto const program = engine::make_shader_program();
    program->description = "Generated with 'Terrain Layer to NL2MAT'\n";
    for (std::size_t index = 0; index != program->footstep_sounds.size(); ++index) {
        program->footstep_sounds[index] = layer.listed_paths[index];
    }
    program->shininess = layer_material_shininess;
    program->color_source = engine::ColorSource::standard_lighting;
    program->alpha_source = engine::AlphaSource::constant;
    program->set_alpha_parameters(1.0f, 0.0f, 0.0f, 0.0f);
    program->diffuse_color = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    program->specular_color = {};
    auto const add_layer_tex_unit = [&program](engine::FilePath const& texture, float repeats, std::int32_t& unit_index) {
        auto* const unit = program->add_tex_unit(&unit_index);
        unit->set_map(texture);
        unit->set_tc_gen_world_position({.x = repeats, .y = 0.0f, .z = 0.0f}, {.x = 0.0f, .y = 0.0f, .z = -repeats});
        unit->add_tc_mod_stage()->set_transform({.x = 1.0f, .y = 0.0f, .z = 0.5f}, {.x = 0.0f, .y = 1.0f, .z = 0.5f});
        return unit;
    };
    auto base_unit = no_tex_unit;
    auto detail_unit = no_tex_unit;
    auto bump_unit = no_tex_unit;
    auto specular_unit = no_tex_unit;
    if (!layer.textures[0].text.empty()) {
        add_layer_tex_unit(layer.textures[0], layer.texture_repeats[0], base_unit);
    }
    if (layer.detail_mode == TerrainLayerDetailMode::multiply && !layer.textures[1].text.empty()) {
        add_layer_tex_unit(layer.textures[1], layer.texture_repeats[1], detail_unit);
    }
    auto& core = program->shader_core;
    if (base_unit == no_tex_unit && detail_unit == no_tex_unit) {
        core += "result.rgb = 1;\n";
    } else if (base_unit != no_tex_unit && detail_unit != no_tex_unit) {
        core += "result.rgb = mul(tex" + std::to_string(base_unit) + ", tex" + std::to_string(detail_unit) + ");\n";
    } else {
        core += "result.rgb = tex" + std::to_string(detail_unit == no_tex_unit ? base_unit : detail_unit) + ";\n";
    }
    core += "result.a = 1;\n";
    if (!layer.textures[2].text.empty()) {
        program->color_source = engine::ColorSource::bump_lighting;
        auto* const unit = add_layer_tex_unit(layer.textures[2], layer.texture_repeats[2], bump_unit);
        if (layer.height_map_enabled) {
            unit->set_bump_height_gloss(layer.height_map_scale);
        } else {
            unit->set_bump_normal_gloss();
        }
    }
    if (!layer.textures[3].text.empty()) {
        program->specular_color = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
        add_layer_tex_unit(layer.textures[3], layer.texture_repeats[2], specular_unit);
        core += "specular = tex" + std::to_string(specular_unit) + ";\n";
    }
    engine::FilePath directory;
    char const* identifier = "4ee97bc1-906d-4051-b303-a0c707244243";
    if (!read_only) {
        directory = file_path();
        identifier = nullptr;
    }
    auto layer_name = layer.name;
    std::erase_if(layer_name, [](char character) { return file_name_forbidden_characters.find(character) != std::string_view::npos; });
    auto file_name = "layer" + std::to_string(layer_index + 1);
    if (!layer_name.empty()) {
        file_name += "_" + layer_name;
    }
    file_name += ".nl2mat";
    directory.append_component(file_name.c_str());
    engine::FilePath chosen;
    if (!choose_file("Save Terrain Layer as Material", ".nl2mat", identifier, &directory, "NoLimits 2 Material file (*.nl2mat)|*.nl2mat||", &chosen,
                     nullptr)) {
        return;
    }
    if (chosen.text.empty()) {
        return;
    }
    engine::JobState job;
    program->save(job, chosen);
}
}
