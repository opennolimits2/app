#include "nolimits/terrain_export_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_combo_box_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/joined_text.hpp"
#include "nolimits/version.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <vector>

namespace nolimits {

namespace {

constexpr auto XML_FORMAT_TEXT = joined_text(application_name, " Terrain Export XML");

void add_format_choice(std::vector<TerrainExportFormatChoice>& choices, char const* text, TerrainExportFormat value, bool initial) {
    auto& choice = choices.emplace_back();
    choice.text.assign(text);
    choice.value = value;
    choice.initial = initial;
}

}

TerrainExportDialog::TerrainExportDialog() {
    {
        engine::FilePath const layout_path("base:data/gui/editor/professional/terrainexport.xml");
        load_path(layout_path, true);
    }
    add_format_choice(format_choices, XML_FORMAT_TEXT.data(), TerrainExportFormat::xml, true);
    add_format_choice(format_choices, "3D Mesh (.glTF)", TerrainExportFormat::gltf, false);
    add_format_choice(format_choices, "3D Mesh (.dae)", TerrainExportFormat::collada, false);
    add_format_choice(format_choices, "3D Mesh (.obj)", TerrainExportFormat::obj, false);
    auto combo = find_combo_box_view("format.combobox");
    if (combo.get() != nullptr) {
        combo->clear_items(false);
        for (auto const& choice : format_choices) {
            combo->add_item(choice.text.c_str(), false);
        }
        combo->refresh_items();
    }
}

void TerrainExportDialog::exchange_data(engine::gui::DataExchange* exchange) {
    auto choice_value = format;
    for (auto const& mapping : format_mappings) {
        if (mapping.format == format) {
            choice_value = mapping.choice_value;
            break;
        }
    }
    std::int32_t selection = -1;
    auto const matching = std::find_if(format_choices.begin(), format_choices.end(), [&](auto const& choice) { return choice.value == choice_value; });
    if (matching != format_choices.end()) {
        selection = static_cast<std::int32_t>(matching - format_choices.begin());
    } else {
        auto const initial = std::find_if(format_choices.begin(), format_choices.end(), [](auto const& choice) { return choice.initial; });
        if (initial != format_choices.end()) {
            selection = static_cast<std::int32_t>(initial - format_choices.begin());
        }
    }
    exchange->integer("format.combobox", &selection);
    if (selection >= 0 && static_cast<std::uint64_t>(selection) < format_choices.size()) {
        format = format_choices[static_cast<std::size_t>(selection)].value;
        return;
    }
    for (auto const& choice : format_choices) {
        if (choice.initial) {
            format = choice.value;
            return;
        }
    }
    format = TerrainExportFormat::xml;
}

}
