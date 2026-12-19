#include "nolimits/editor_import_export_commands.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/locale_scope.hpp"
#include "engine/log_function.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_doubles.hpp"
#include "nolimits/chosen_files.hpp"
#include "nolimits/commands/replace_terrain_command.hpp"
#include "nolimits/editor_import_coaster.hpp"
#include "nolimits/editor_park_actions.hpp"
#include "nolimits/joined_text.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_environment.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/terrain_layers_setup.hpp"
#include "nolimits/terrain_vertex.hpp"
#include "nolimits/terrain_water_setup.hpp"
#include "nolimits/version.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr auto IMPORT_TITLE = joined_text("Import ", application_name, " Terrain from XML");
constexpr std::int32_t SUPPORTED_DIMENSION = 0x301;
constexpr std::size_t MAXIMUM_TOKEN_LENGTH = 8;
}

void import_terrain(Park* park, Editor* editor) {
    if (park == nullptr) {
        engine::log_leveled(engine::LogLevel::error, "%s\n", "Park needs to be opened");
        return;
    }
    ChosenFiles chosen;
    engine::gui::FileDialogFlag const flags{};
    auto accepted = false;
    {
        engine::FilePath default_path("terrain.xml");
        accepted = choose_existing_files(IMPORT_TITLE.data(), ".xml", "778fad05-eafa-4e49-ac9e-6d177a50fd62", &default_path, "XML file (*.xml)|*.xml||", &chosen.files, nullptr, &flags);
    }
    if (!accepted) {
        return;
    }
    engine::ClassicLocaleScope const locale;
    engine::JobState job;
    engine::XMLDocumentScope document_scope;
    auto& document = document_scope.document;
    auto const* const path = chosen.files.data();
    auto error = document.load_path(*path);
    if (error != nullptr) {
        job.add_load_error(error);
        return;
    }
    auto* const root = document.root.get();
    if (root == nullptr || root->name != "root") {
        job.add_path_error_formatted(*path, "no <root> tag found");
        return;
    }
    auto* const terrain_tag = root->find_tag_element("terrain");
    if (terrain_tag == nullptr) {
        job.add_path_error_formatted(*path, "no <terrain> tag found");
        return;
    }
    std::int32_t dimension_x = 0;
    std::int32_t dimension_y = 0;
    double quad_size = 0;
    if (!terrain_tag->get_int32_attribute("dimX", dimension_x)) {
        job.add_path_error_formatted(*path, "missing attribute 'dimX'");
        return;
    }
    if (!terrain_tag->get_int32_attribute("dimY", dimension_y)) {
        job.add_path_error_formatted(*path, "missing attribute 'dimY'");
        return;
    }
    if (!terrain_tag->get_double_attribute("quadSize", quad_size)) {
        job.add_path_error_formatted(*path, "missing attribute 'quadSize'");
        return;
    }
    if (dimension_x != SUPPORTED_DIMENSION || dimension_y != SUPPORTED_DIMENSION || quad_size != 2.0) {
        job.add_path_error_formatted(*path, "unsupported terrain dimension");
        return;
    }
    auto* const heights_tag = terrain_tag->find_tag_element("heights");
    if (heights_tag == nullptr) {
        job.add_path_error_formatted(*path, "no <heights> tag found");
        return;
    }
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    auto const vertex_total = static_cast<std::int64_t>(dimension_y) * static_cast<std::int64_t>(dimension_x);
    auto const decode_hex_values = [vertex_total](std::string const& text, std::vector<std::uint32_t>& values) {
        values.reserve(static_cast<std::size_t>(vertex_total));
        auto const value_limit = static_cast<std::uint32_t>(vertex_total);
        auto const* token = text.c_str();
        while (*token != 0) {
            if (static_cast<unsigned char>(*token) < 0x21) {
                ++token;
                continue;
            }
            std::size_t length = 1;
            while (static_cast<unsigned char>(token[length]) > 0x20) {
                ++length;
            }
            if (value_limit == values.size() || length > MAXIMUM_TOKEN_LENGTH) {
                return false;
            }
            std::string const buffer(token, length);
            unsigned int value = 0;
            if (std::sscanf(buffer.c_str(), "%X", &value) != 1) {
                return false;
            }
            values.push_back(value);
            token += length;
        }
        return static_cast<std::size_t>(vertex_total) == values.size();
    };
    std::int32_t heights_count = 0;
    auto const heights_count_found = heights_tag->get_int32_attribute("count", heights_count);
    if (!(heights_count_found && heights_count == static_cast<std::int32_t>(vertex_total))) {
        job.add_path_error_formatted(*path, "Invalid <heights> tag");
        return;
    }
    std::vector<double> heights(static_cast<std::size_t>(vertex_total));
    if (!engine::decode_tag_doubles(heights_tag, static_cast<std::int32_t>(vertex_total), heights.data())) {
        job.add_path_error_formatted(*path, "Cannot decode values in <heights> tag");
        return;
    }
    TerrainOwner terrain(new Terrain(job));
    ASSERT(static_cast<std::int32_t>(vertex_total) == terrain->vertex_count);
    terrain.get()->compute(job, park);
    if (dimension_y >= 1 && dimension_x >= 1) {
        std::size_t height_index = 0;
        for (std::int32_t z = 0; z < dimension_y; ++z) {
            for (std::int32_t x = 0; x < dimension_x; ++x) {
                terrain->vertices[terrain->vertex_count_z * x + z].set_height(static_cast<float>(heights[height_index]));
                ++height_index;
            }
        }
    }
    auto* const intensities_tag = terrain_tag->find_tag_element("intensities");
    if (intensities_tag != nullptr) {
        std::int32_t intensities_count = 0;
        auto const intensities_count_found = intensities_tag->get_int32_attribute("count", intensities_count);
        if (!(intensities_count_found && intensities_count == static_cast<std::int32_t>(vertex_total))) {
            job.add_path_error_formatted(*path, "Invalid <intensities> tag");
            return;
        }
        auto const* const intensities_text = intensities_tag->text();
        if (intensities_text == nullptr) {
            job.add_path_error_formatted(*path, "Cannot read values in <intensities> tag");
            return;
        }
        std::vector<std::uint32_t> intensities;
        if (!decode_hex_values(*intensities_text, intensities)) {
            job.add_path_error_formatted(*path, "Cannot decode values in <intensities> tag");
            return;
        }
        if (dimension_y >= 1 && dimension_x >= 1) {
            std::size_t intensity_index = 0;
            for (std::int32_t z = 0; z < dimension_y; ++z) {
                for (std::int32_t x = 0; x < dimension_x; ++x) {
                    terrain->vertices[terrain->vertex_count_z * x + z].layer_weights = intensities[intensity_index];
                    ++intensity_index;
                }
            }
        }
    }
    auto* const manual_layer_flags_tag = terrain_tag->find_tag_element("manuallayerflags");
    if (manual_layer_flags_tag != nullptr) {
        std::int32_t manual_layer_flags_count = 0;
        auto const manual_layer_flags_count_found = manual_layer_flags_tag->get_int32_attribute("count", manual_layer_flags_count);
        if (!(manual_layer_flags_count_found && manual_layer_flags_count == static_cast<std::int32_t>(vertex_total))) {
            job.add_path_error_formatted(*path, "Invalid <manuallayerflags> tag");
            return;
        }
        auto const* const manual_layer_flags_text = manual_layer_flags_tag->text();
        if (manual_layer_flags_text == nullptr) {
            job.add_path_error_formatted(*path, "Cannot read values in <manuallayerflags> tag");
            return;
        }
        std::vector<std::uint32_t> manual_layer_flags;
        if (!decode_hex_values(*manual_layer_flags_text, manual_layer_flags)) {
            job.add_path_error_formatted(*path, "Cannot decode values in <manuallayerflags> tag");
            return;
        }
        std::size_t flags_index = 0;
        for (std::int32_t z = 0; z < dimension_y; ++z) {
            for (std::int32_t x = 0; x < dimension_x; ++x) {
                terrain->vertices[terrain->vertex_count_z * x + z].manual_layer_flags = static_cast<std::uint8_t>(manual_layer_flags[flags_index]);
                ++flags_index;
            }
        }
    }
    TerrainLayersSetupScope layers_scope;
    TerrainWaterSetupScope water_scope;
    if (layers_scope.setup.parse(job, root, *path)) {
        terrain->finish(layers_scope.setup.layer_count);
        for (std::int32_t index = 0; index < layers_scope.setup.layer_count; ++index) {
            terrain->set_layer(index, layers_scope.setup.layers[static_cast<std::size_t>(index)]);
        }
    }
    if (water_scope.setup.parse(job, root, *path)) {
        auto const& water = water_scope.setup.water;
        terrain->water.diffuse_texture.assign(water.diffuse_texture);
        terrain->water.bump_texture.assign(water.bump_texture);
        terrain->water.assign_values(water);
    }
    terrain->update_changed_vertices(job, false, true, true, true);
    auto command = ReplaceTerrainCommand::create(park, terrain, "Import Terrain");
    if (editor != nullptr) {
        editor->execute_command(&job, command.get());
    } else {
        park->execute(&job, command.get());
    }
}
}
