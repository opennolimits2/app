#include "nolimits/terrain_water_setup.hpp"

#include "engine/embedded_bitmap.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace nolimits {

namespace {

constexpr auto DEFAULT_REPEATS = 1.0f;
constexpr std::uint32_t BUMP_MODE_LIMIT = 2;

}

TerrainWaterSetup::TerrainWaterSetup() {
    reset();
}

void TerrainWaterSetup::reset() {
    preview.reset();
    description.clear();
    water.enabled = false;
    water.wave_strength = DEFAULT_REPEATS;
    water.reflection = 0.5f;
    water.diffuse_texture.clear();
    water.bump_texture.clear();
    water.density = 0.7f;
    water.diffuse_repeats = DEFAULT_REPEATS;
    water.bump_repeats = DEFAULT_REPEATS;
    water.height_map_scale = 2.2f;
}

bool TerrainWaterSetup::save(engine::JobState& job, engine::FilePath const& path) const {
    auto const file = engine::open_normal_file(path);
    if (file == nullptr) {
        return false;
    }
    engine::XMLDocumentScope scope;
    scope.document.latin1 = false;
    auto* const root = scope.document.create_root("root");
    write(job, root, path);
    scope.document.format("  ");
    auto error = scope.document.save(file.get());
    auto const saved = error == nullptr;
    if (!saved) {
        job.add_error_object("Cannot save layer setup", error);
    }
    return saved;
}

void TerrainWaterSetup::write(engine::JobState& job, engine::XMLTagElement* root, engine::FilePath const& path) const {
    engine::FilePath directory;
    engine::FilePath relative;
    path.get_directory(directory);
    auto* const tag = root->add_tag_element("terrainwatersetup");
    if (!description.empty()) {
        tag->add_tag_with_text_string("description", description);
    }
    if (preview != nullptr) {
        engine::save_embedded_bitmap(job, preview.get(), "previewimage", tag);
    }
    tag->add_tag_with_double("density", static_cast<double>(water.density));
    tag->add_tag_with_double("diffuserepeats", static_cast<double>(water.diffuse_repeats));
    tag->add_tag_with_double("bumprepeats", static_cast<double>(water.bump_repeats));
    tag->add_tag_with_int32("bumpmode", water.enabled);
    tag->add_tag_with_double("wavefactor", static_cast<double>(water.wave_strength));
    tag->add_tag_with_double("reflection", static_cast<double>(water.reflection));
    tag->add_tag_with_double("bumpheightmapscale", static_cast<double>(water.height_map_scale));
    directory.relative_path_via_original(water.diffuse_texture, relative);
    tag->add_tag_with_text_string("diffusetexture", relative.text);
    directory.relative_path_via_original(water.bump_texture, relative);
    tag->add_tag_with_text_string("bumptexture", relative.text);
}

bool TerrainWaterSetup::load(engine::JobState& job, engine::FilePath const& path) {
    reset();
    auto const file = job.open_file(path, false);
    if (file == nullptr) {
        return false;
    }
    engine::XMLDocumentScope scope;
    auto error = scope.document.load(file.get());
    if (error != nullptr) {
        job.add_load_error(error);
        return false;
    }
    auto* const root = scope.document.root.get();
    if (root == nullptr || root->name != "root") {
        return false;
    }
    return parse(job, root, path);
}

bool TerrainWaterSetup::parse(engine::JobState& job, engine::XMLTagElement* root, engine::FilePath const& path) {
    auto* const tag = root->find_tag_element("terrainwatersetup");
    if (tag == nullptr) {
        return false;
    }
    engine::FilePath directory;
    path.get_directory(directory);
    description.clear();
    std::string text;
    if (tag->get_tag_text("description", text)) {
        description = text;
    }
    preview = engine::load_embedded_bitmap(job, tag, "previewimage");
    double value;
    if (tag->get_tag_double("density", value)) {
        water.density = static_cast<float>(value);
    }
    if (tag->get_tag_double("diffuserepeats", value)) {
        water.diffuse_repeats = static_cast<float>(value);
    }
    if (tag->get_tag_double("wavefactor", value)) {
        water.wave_strength = static_cast<float>(value);
    }
    if (tag->get_tag_double("reflection", value)) {
        water.reflection = static_cast<float>(value);
    }
    if (tag->get_tag_double("bumpheightmapscale", value)) {
        water.height_map_scale = static_cast<float>(value);
    }
    if (tag->get_tag_double("bumprepeats", value)) {
        water.bump_repeats = static_cast<float>(value);
    }
    std::int32_t bump_mode = 0;
    if (tag->get_tag_int32("bumpmode", bump_mode)) {
        auto const accepted = static_cast<std::uint32_t>(bump_mode) < BUMP_MODE_LIMIT;
        water.enabled = accepted && bump_mode != 0;
    }
    tag->get_tag_text("diffusetexture", text);
    {
        engine::FilePath relative(text);
        directory.resolve_relative(relative, water.diffuse_texture);
    }
    tag->get_tag_text("bumptexture", text);
    {
        engine::FilePath relative(text);
        directory.resolve_relative(relative, water.bump_texture);
    }
    return true;
}

}
