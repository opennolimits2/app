#include "nolimits/terrain_layers_setup.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "engine/xml.hpp"

#include "engine/embedded_bitmap.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/park_write_chunks.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/terrain_value_cluster.hpp"
#include "nolimits/terrain_value_clusters.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::size_t MAXIMUM_LAYER_COUNT = 8;
constexpr std::size_t REPEATS_COUNT = 4;
constexpr std::int32_t MAXIMUM_REPEATS_INDEX = 3;
constexpr std::uint32_t REPEATS_INDEX_LIMIT = 4;
constexpr std::size_t FOOTSTEP_SOUND_COUNT = 4;

std::size_t clamped_repeats_index(std::int32_t index) {
    auto const upper = index < MAXIMUM_REPEATS_INDEX ? index : MAXIMUM_REPEATS_INDEX;
    return static_cast<std::size_t>(upper > 0 ? upper : 0);
}

double repeats_text_value(TerrainValueClusters const& clusters, std::size_t index) {
    if (clusters.clusters.size() > index) {
        return static_cast<double>(clusters.clusters.data()[index].value);
    }
    return 0.03f;
}

void read_texture_repeats(engine::XMLTagElement* tag, engine::XMLTagIterator& iterator, std::array<float, REPEATS_COUNT>& repeats) {
    iterator = tag->tag_elements("texrepeats");
    for (auto& repeat : repeats) {
        auto* const element = iterator.next();
        if (element == nullptr) {
            return;
        }
        double value;
        auto const parsed = element->get_double_text(value);
        repeat = std::fabs(parsed ? static_cast<float>(value) : repeat);
    }
    while (iterator.next() != nullptr) {
    }
}

}

void TerrainLayersSetup::read_path(engine::XMLTagElement* layer_tag, char const* name, std::string& text, engine::FilePath const& directory,
                                   engine::FilePath& destination) {
    layer_tag->get_tag_text(name, text);
    engine::FilePath relative(text);
    directory.resolve_relative(relative, destination);
}

void TerrainLayersSetup::read_repeats_with_index(engine::XMLTagElement* layer_tag, char const* index_name, char const* value_name, std::int32_t& index,
                                                 std::array<float, 4> const& repeats, double& value, float& destination) {
    layer_tag->get_tag_int32(index_name, index);
    destination = repeats[clamped_repeats_index(index)];
    if (layer_tag->get_tag_double(value_name, value)) {
        destination = std::fabs(static_cast<float>(value));
    }
}

bool TerrainLayersSetup::read_value(engine::XMLTagElement* layer_tag, char const* name, double& value, float& destination) {
    if (!layer_tag->get_tag_double(name, value)) {
        return false;
    }
    destination = static_cast<float>(value);
    return true;
}

TerrainLayersSetup::TerrainLayersSetup() {
    reset();
}

void TerrainLayersSetup::reset() {
    preview.reset();
    description.clear();
    layer_count = 0;
    for (auto& layer : layers) {
        layer.reset_to_defaults();
    }
}

bool TerrainLayersSetup::save(engine::JobState& job, engine::FilePath const& path) const {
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

void TerrainLayersSetup::write(engine::JobState& job, engine::XMLTagElement* root, engine::FilePath const& path) const {
    engine::FilePath directory;
    engine::FilePath relative;
    std::string footstep_sounds;
    path.get_directory(directory);
    auto* const tag = root->add_tag_element("terrainlayersetup");
    if (!description.empty()) {
        tag->add_tag_with_text_string("description", description);
    }
    if (preview != nullptr) {
        engine::save_embedded_bitmap(job, preview.get(), "previewimage", tag);
    }
    TerrainValueClusters clusters;
    for (std::int32_t index = 0; index < layer_count; ++index) {
        auto const& layer = layers[static_cast<std::size_t>(index)];
        if (!layer.textures[0].text.empty()) {
            clusters.add(layer.texture_repeats[0]);
        }
        if (!layer.textures[1].text.empty()) {
            clusters.add(layer.texture_repeats[1]);
        }
        if (!layer.textures[2].text.empty()) {
            clusters.add(layer.texture_repeats[2]);
        }
    }
    for (std::size_t repeat = 0; repeat != REPEATS_COUNT; ++repeat) {
        tag->add_tag_with_double("texrepeats", repeats_text_value(clusters, repeat));
    }
    for (std::int32_t index = 0; index < layer_count; ++index) {
        auto const& layer = layers[static_cast<std::size_t>(index)];
        auto* const layer_tag = tag->add_tag_element("layer");
        layer_tag->add_tag_with_text_string("name", layer.name);
        if (!layer.description.empty()) {
            layer_tag->add_tag_with_text_string("description", layer.description);
        }
        if (!layer.textures[0].text.empty()) {
            layer_tag->add_tag_with_double("baserepeats", static_cast<double>(layer.texture_repeats[0]));
        }
        if (!layer.textures[1].text.empty()) {
            layer_tag->add_tag_with_double("detailrepeats", static_cast<double>(layer.texture_repeats[1]));
        }
        if (!layer.textures[2].text.empty()) {
            layer_tag->add_tag_with_double("bumprepeats", static_cast<double>(layer.texture_repeats[2]));
        }
        layer_tag->add_tag_with_int32("baserepeatsindex",
                                      static_cast<std::int32_t>(clusters.clamped_index_from_value(layer.texture_repeats[0], REPEATS_INDEX_LIMIT)));
        layer_tag->add_tag_with_int32("detailrepeatsindex",
                                      static_cast<std::int32_t>(clusters.clamped_index_from_value(layer.texture_repeats[1], REPEATS_INDEX_LIMIT)));
        layer_tag->add_tag_with_int32("bumprepeatsindex",
                                      static_cast<std::int32_t>(clusters.clamped_index_from_value(layer.texture_repeats[2], REPEATS_INDEX_LIMIT)));
        layer_tag->add_tag_with_double("bumpheightmapscale", static_cast<double>(layer.height_map_scale));
        layer_tag->add_tag_with_bool("bumpheightmapenable", layer.height_map_enabled);
        layer_tag->add_tag_with_bool("autopaintenable", layer.autopaint_enabled);
        layer_tag->add_tag_with_double("autopaintminheight", static_cast<double>(layer.height_trapezoid.points[0]));
        layer_tag->add_tag_with_double("autopaintminheightinner", static_cast<double>(layer.height_trapezoid.points[1]));
        layer_tag->add_tag_with_double("autopaintmaxheightinner", static_cast<double>(layer.height_trapezoid.points[2]));
        layer_tag->add_tag_with_double("autopaintmaxheight", static_cast<double>(layer.height_trapezoid.points[3]));
        layer_tag->add_tag_with_double("autopaintminslope", static_cast<double>(layer.slope_trapezoid.points[0]));
        layer_tag->add_tag_with_double("autopaintminslopeinner", static_cast<double>(layer.slope_trapezoid.points[1]));
        layer_tag->add_tag_with_double("autopaintmaxslopeinner", static_cast<double>(layer.slope_trapezoid.points[2]));
        layer_tag->add_tag_with_double("autopaintmaxslope", static_cast<double>(layer.slope_trapezoid.points[3]));
        layer_tag->add_tag_with_double("autopaintcoverage", static_cast<double>(layer.strength_and_noise_strength[0]));
        layer_tag->add_tag_with_double("autopaintnoise", static_cast<double>(layer.strength_and_noise_strength[1]));
        layer_tag->add_tag_with_double("autopaintnoisedetail", static_cast<double>(layer.noise_scale));
        layer_tag->add_tag_with_double("autopaintnoisecontrast", static_cast<double>(layer.noise_contrast));
        layer_tag->add_tag_with_double("autopaintnoisebias", static_cast<double>(layer.noise_bias));
        layer_tag->add_tag_with_bool("newCoverageAndNoise", true);
        layer_tag->add_relative_path_tag("basetexture", directory, layer.textures[0], relative);
        layer_tag->add_relative_path_tag("detailtexture", directory, layer.textures[1], relative);
        layer_tag->add_relative_path_tag("bumptexture", directory, layer.textures[2], relative);
        layer_tag->add_relative_path_tag("speculartexture", directory, layer.textures[3], relative);
        layer_tag->add_relative_path_tag("autoplantobject", directory, layer.autoplant_object, relative);
        directory.join_relative_paths(FOOTSTEP_SOUND_COUNT, layer.listed_paths.data(), false, footstep_sounds);
        layer_tag->add_tag_with_text_string("footstepsounds", footstep_sounds);
    }
}

bool TerrainLayersSetup::load(engine::JobState& job, engine::FilePath const& path) {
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

bool TerrainLayersSetup::parse(engine::JobState& job, engine::XMLTagElement* root, engine::FilePath const& path) {
    auto* const tag = root->find_tag_element("terrainlayersetup");
    if (tag == nullptr) {
        return false;
    }
    std::vector<engine::FilePath> resolved_paths;
    engine::FilePath directory;
    path.get_directory(directory);
    description.clear();
    std::string text;
    if (tag->get_tag_text("description", text)) {
        description = text;
    }
    preview = engine::load_embedded_bitmap(job, tag, "previewimage");
    engine::XMLTagIterator iterator;
    std::array<float, REPEATS_COUNT> repeats;
    repeats.fill(0.03f);
    read_texture_repeats(tag, iterator, repeats);
    layer_count = 0;
    iterator = tag->tag_elements("layer");
    std::int32_t repeats_index = 0;
    double value;
    while (auto* const layer_tag = iterator.next()) {
        if (layer_count < static_cast<std::int32_t>(MAXIMUM_LAYER_COUNT)) {
            auto& layer = layers[static_cast<std::size_t>(layer_count)];
            layer_tag->get_tag_text("name", layer.name);
            layer.description.clear();
            layer_tag->get_tag_text("description", layer.description);
            read_repeats_with_index(layer_tag, "baserepeatsindex", "baserepeats", repeats_index, repeats, value, layer.texture_repeats[0]);
            read_repeats_with_index(layer_tag, "detailrepeatsindex", "detailrepeats", repeats_index, repeats, value, layer.texture_repeats[1]);
            read_repeats_with_index(layer_tag, "bumprepeatsindex", "bumprepeats", repeats_index, repeats, value, layer.texture_repeats[2]);
            read_value(layer_tag, "bumpheightmapscale", value, layer.height_map_scale);
            layer_tag->get_tag_bool("bumpheightmapenable", layer.height_map_enabled);
            layer_tag->get_tag_bool("autopaintenable", layer.autopaint_enabled);
            auto& heights = layer.height_trapezoid.points;
            read_value(layer_tag, "autopaintminheight", value, heights[0]);
            auto const inner_heights_given =
                read_value(layer_tag, "autopaintminheightinner", value, heights[1]) && read_value(layer_tag, "autopaintmaxheightinner", value, heights[2]);
            read_value(layer_tag, "autopaintmaxheight", value, heights[3]);
            auto& slopes = layer.slope_trapezoid.points;
            read_value(layer_tag, "autopaintminslope", value, slopes[0]);
            auto const inner_slopes_given =
                read_value(layer_tag, "autopaintminslopeinner", value, slopes[1]) && read_value(layer_tag, "autopaintmaxslopeinner", value, slopes[2]);
            read_value(layer_tag, "autopaintmaxslope", value, slopes[3]);
            layer.height_trapezoid.complete(inner_heights_given, -50.0f, 1000.0f);
            layer.slope_trapezoid.complete(inner_slopes_given, 0.0f, 90.0f);
            read_value(layer_tag, "autopaintcoverage", value, layer.strength_and_noise_strength[0]);
            read_value(layer_tag, "autopaintnoise", value, layer.strength_and_noise_strength[1]);
            read_value(layer_tag, "autopaintnoisedetail", value, layer.noise_scale);
            if (!read_value(layer_tag, "autopaintnoisecontrast", value, layer.noise_contrast)) {
                layer.noise_contrast = 1.0f;
            }
            if (!read_value(layer_tag, "autopaintnoisebias", value, layer.noise_bias)) {
                layer.noise_bias = 0.5f;
            }
            auto coverage_and_noise_current = false;
            if (!layer_tag->get_tag_bool("newCoverageAndNoise", coverage_and_noise_current) || !coverage_and_noise_current) {
                TerrainLayerValues::convert_legacy_coverage_and_noise(layer.strength_and_noise_strength[0], layer.strength_and_noise_strength[1]);
            }
            read_path(layer_tag, "basetexture", text, directory, layer.textures[0]);
            read_path(layer_tag, "detailtexture", text, directory, layer.textures[1]);
            read_path(layer_tag, "bumptexture", text, directory, layer.textures[2]);
            read_path(layer_tag, "speculartexture", text, directory, layer.textures[3]);
            read_path(layer_tag, "autoplantobject", text, directory, layer.autoplant_object);
            layer_tag->get_tag_text("footstepsounds", text);
            directory.resolve_relative_paths(text.c_str(), false, resolved_paths);
            for (std::size_t sound = 0; sound != FOOTSTEP_SOUND_COUNT; ++sound) {
                if (resolved_paths.size() > sound) {
                    layer.listed_paths[sound].assign(resolved_paths[sound]);
                } else {
                    layer.listed_paths[sound].clear();
                }
            }
        }
        ++layer_count;
    }
    return true;
}
}
